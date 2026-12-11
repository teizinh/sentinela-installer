#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QSysInfo>
#include <QRegularExpression>
#include <QUrl>
#include <QVBoxLayout>
#include <tuple>
#include <vector>

static std::tuple<int, int, int> parseSemver(const QString &raw) {
    QRegularExpression re("(\\d+)\\.(\\d+)(?:\\.(\\d+))?");
    auto m = re.match(raw);
    if (!m.hasMatch()) return {0, 0, 0};
    return {m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).isEmpty() ? 0 : m.captured(3).toInt()};
}

static bool isNewerVersion(const QString &latest, const QString &installed) {
    return parseSemver(latest) > parseSemver(installed);
}

enum class Lang { En, Pt };

struct ProductSpec {
    QString id;
    QString name;
    QString tagEn;
    QString tagPt;
    QString descEn;
    QString descPt;
    QString fullHtmlEn;
    QString fullHtmlPt;
    bool linuxOnly;
};

struct ProductCard {
    ProductSpec spec;
    QString assetName;
    QString installedPath;
    QString installedVer;
    QString latestTag;
    QString downloadUrl;

    QFrame *frame = nullptr;
    QLabel *titleLbl = nullptr;
    QLabel *descLbl = nullptr;
    QLabel *metaLbl = nullptr;
    QPushButton *moreBtn = nullptr;
    QPushButton *openBtn = nullptr;
    QPushButton *actionBtn = nullptr;
    QPushButton *removeBtn = nullptr;
};

static const char *APP_STYLESHEET = R"(
    QMainWindow, QDialog, QWidget#root, QWidget#scrollContent {
        background-color: #1e1e1e;
        color: #f6f5f4;
        font-family: "Inter", "Cantarell", "Noto Sans", sans-serif;
    }
    QFrame#card {
        background-color: #2a2a2a;
        border: 1px solid #383838;
        border-radius: 12px;
    }
    QFrame#card:hover {
        border-color: #4a4a4a;
        background-color: #2e2e2e;
    }
    QScrollArea {
        border: none;
        background-color: transparent;
    }
    QComboBox {
        background-color: #2a2a2a;
        color: #deddda;
        border: 1px solid #3d3d3d;
        border-radius: 8px;
        padding: 5px 12px;
        font-size: 12px;
    }
    QComboBox::drop-down { border: none; width: 18px; }
    QComboBox QAbstractItemView {
        background-color: #2a2a2a;
        color: #f6f5f4;
        selection-background-color: #3d3d3d;
        border: 1px solid #4a4a4a;
    }
    QProgressBar {
        background-color: #2a2a2a;
        border: none;
        border-radius: 3px;
        height: 6px;
    }
    QProgressBar::chunk {
        background-color: #f6f5f4;
        border-radius: 3px;
    }
    QPushButton#primary {
        background-color: #f6f5f4;
        color: #1e1e1e;
        border: none;
        border-radius: 8px;
        font-size: 12px;
        font-weight: 600;
        padding: 8px 16px;
        min-width: 98px;
    }
    QPushButton#primary:hover { background-color: #deddda; }
    QPushButton#primary:disabled { background-color: #383838; color: #77767b; }
    QPushButton#secondary {
        background-color: #353535;
        color: #deddda;
        border: 1px solid #454545;
        border-radius: 8px;
        font-size: 12px;
        padding: 7px 12px;
    }
    QPushButton#secondary:hover { background-color: #424242; color: #ffffff; }
    QPushButton#link {
        background-color: transparent;
        color: #c0bfbc;
        border: none;
        padding: 2px 0px;
        font-size: 12px;
        font-weight: 600;
        text-align: left;
    }
    QPushButton#link:hover { color: #ffffff; text-decoration: underline; }
    QPushButton#ghost {
        background-color: #353535;
        color: #deddda;
        border: 1px solid #454545;
        border-radius: 8px;
        font-size: 12px;
        padding: 7px 12px;
    }
    QPushButton#ghost:hover { background-color: #45292a; color: #f66151; border-color: #7a3335; }
)";

class InstallerWindow : public QMainWindow {
    Q_OBJECT
public:
    InstallerWindow(QWidget *parent = nullptr) : QMainWindow(parent) {
        setWindowTitle("Sentinela");
        setFixedSize(650, 565);
        setStyleSheet(APP_STYLESHEET);

        auto *central = new QWidget(this);
        central->setObjectName("root");
        auto *root = new QVBoxLayout(central);
        root->setContentsMargins(24, 22, 24, 18);
        root->setSpacing(14);

        // Header bar
        auto *header = new QHBoxLayout();
        auto *titleCol = new QVBoxLayout();
        titleCol->setSpacing(3);

        titleLbl = new QLabel("Sentinela");
        titleLbl->setStyleSheet("font-size: 22px; font-weight: 700; color: #ffffff;");
        subtitleLbl = new QLabel();
        subtitleLbl->setStyleSheet("font-size: 12px; color: #9a9996;");
        titleCol->addWidget(titleLbl);
        titleCol->addWidget(subtitleLbl);

        auto *rightTop = new QHBoxLayout();
        rightTop->setSpacing(8);
        githubHeaderBtn = new QPushButton("GitHub ↗");
        githubHeaderBtn->setObjectName("secondary");
        connect(githubHeaderBtn, &QPushButton::clicked, this, []() {
            QDesktopServices::openUrl(QUrl("https://github.com/teizinh/sentinela"));
        });

        langCombo = new QComboBox();
        langCombo->addItem("English", static_cast<int>(Lang::En));
        langCombo->addItem("Português", static_cast<int>(Lang::Pt));
        connect(langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &InstallerWindow::onLangChanged);

        rightTop->addWidget(githubHeaderBtn);
        rightTop->addWidget(langCombo);

        header->addLayout(titleCol);
        header->addStretch();
        header->addLayout(rightTop);
        root->addLayout(header);

        // Product cards
        std::vector<ProductSpec> specs = {
            {
                "sentinela", "Sentinela",
                "Terminal SOC", "Terminal SOC",
                "Real-time NIDS, multi-protocol honeypots, covert tunnel detection & auto-ban firewall.",
                "NIDS em tempo real, honeypots multi-protocolo, deteção de túneis e auto-ban na firewall.",
                "<h3>What is Sentinela?</h3>"
                "<p>A high-performance <b>Network Intrusion Detection System (NIDS)</b>, multi-protocol honeypot, and interactive SOC defense terminal written in 100% Rust.</p>"
                "<h3>Key Features</h3>"
                "<ul>"
                "<li><b>Raw Packet & Scan Detection:</b> Detects Nmap SYN stealth scans, port sweeps, SYN floods, and ARP spoofing (<code>AF_PACKET</code> on Linux).</li>"
                "<li><b>Multi-Protocol Honeypots:</b> Decoy listeners on ports like 2121 (FTP), 2222 (SSH), 2323 (Telnet), 8080/8443 (HTTP/HTTPS) with credential harvesting & session recording.</li>"
                "<li><b>Covert Channel Watchdog:</b> DNS tunneling (high entropy / DGA), ICMP covert tunnels, and anti-ransomware honeyfile canary.</li>"
                "<li><b>Active Defense:</b> One-key IP ban (<code>DROP</code> firewall), network Killswitch, auto-ban by threat score, MITRE ATT&amp;CK mapping, and Gotify/Discord/Slack webhooks.</li>"
                "<li><b>Built-in Self-Updater:</b> Run <code>sentinela update</code> or press <code>V</code> inside the TUI.</li>"
                "</ul>"
                "<h3>Requirements & Quick Usage</h3>"
                "<p><b>Linux:</b> Run with <code>sudo sentinela</code> (or grant <code>CAP_NET_RAW</code>) for raw SYN/ARP capture.<br>"
                "<b>Windows:</b> Run as Administrator for firewall &amp; socket inspection (no extra drivers needed).<br>"
                "<b>Quick flags:</b> <code>sentinela --auto-ban</code> · <code>sentinela --hub http://IP:8765</code> · <code>sentinela update</code></p>",

                "<h3>O que é o Sentinela?</h3>"
                "<p>Um <b>Sistema de Deteção de Intrusão em Rede (NIDS)</b>, honeypot multi-protocolo e terminal SOC interativo de defesa escrito em 100% Rust.</p>"
                "<h3>Funcionalidades Principais</h3>"
                "<ul>"
                "<li><b>Deteção de Scans e Ataques Raw:</b> Apanha scans Nmap (<code>-sS</code>), varrimentos de portas, SYN floods e ARP spoofing (via <code>AF_PACKET</code> no Linux).</li>"
                "<li><b>Honeypots Multi-Protocolo:</b> Armadilhas nas portas 2121 (FTP), 2222 (SSH), 2323 (Telnet), 8080/8443 (HTTP/HTTPS) com captura de credenciais e gravação de sessão.</li>"
                "<li><b>Túneis Ocultos & Canário:</b> Analisador de entropia DNS/DGA, túneis ICMP e ficheiro-isca anti-ransomware.</li>"
                "<li><b>Defesa Ativa:</b> Ban cirúrgico de IPs na firewall (<code>DROP</code>), Killswitch de rede, Auto-Ban por Threat Score, mapeamento MITRE ATT&amp;CK e webhooks (Gotify, Discord, Slack).</li>"
                "<li><b>Auto-Atualização:</b> Corre <code>sentinela update</code> no terminal ou tecla <code>V</code> dentro do dashboard.</li>"
                "</ul>"
                "<h3>Requisitos & Como Usar</h3>"
                "<p><b>Linux:</b> Corre com <code>sudo sentinela</code> (ou <code>CAP_NET_RAW</code>) para captura raw.<br>"
                "<b>Windows:</b> Corre como Administrador para firewall e sockets (sem drivers extra).<br>"
                "<b>Comandos rápidos:</b> <code>sentinela --auto-ban</code> · <code>sentinela --hub http://IP:8765</code> · <code>sentinela update</code></p>",
                false
            },
            {
                "sentinela-hub", "Sentinela Hub",
                "Desktop SIEM", "SIEM Desktop",
                "Native GUI to centralize multiple Sentinela nodes with 2D threat map & MITRE ATT&CK.",
                "Interface gráfica nativa para centralizar vários nós Sentinela com mapa 2D & MITRE ATT&CK.",
                "<h3>What is Sentinela Hub?</h3>"
                "<p>A native Rust desktop <b>SIEM & Multi-Host Threat Correlation Center</b> designed to monitor all your Sentinela nodes from a single screen.</p>"
                "<h3>Key Features</h3>"
                "<ul>"
                "<li><b>Multi-Host Correlation:</b> Receives live heartbeats and incidents from laptops, desktops, and servers running Sentinela.</li>"
                "<li><b>2D Threat Map:</b> Visualizes attacker origins, geo-IP telemetry, and active threat flows across hosts.</li>"
                "<li><b>Forensic Raio-X & MITRE ATT&amp;CK:</b> Deep-dive into payloads, credential attempts, and attack stages.</li>"
                "</ul>"
                "<h3>How to Connect Nodes</h3>"
                "<p>Start <b>Sentinela Hub</b> on your main machine, then point any Sentinela node to it:<br>"
                "<code>sentinela --hub http://&lt;hub-ip&gt;:8765</code></p>",

                "<h3>O que é o Sentinela Hub?</h3>"
                "<p>Um <b>Centro SIEM e Correlação Multi-Host</b> com interface gráfica nativa em Rust para gerir vários nós Sentinela num só ecrã.</p>"
                "<h3>Funcionalidades Principais</h3>"
                "<ul>"
                "<li><b>Correlação Multi-Host:</b> Recebe heartbeats e incidentes em tempo real de portáteis, desktops e servidores com o Sentinela.</li>"
                "<li><b>Mapa de Ameaças 2D:</b> Mostra a origem geográfica dos atacantes e o fluxo de ataques entre máquinas.</li>"
                "<li><b>Raio-X Forense & MITRE ATT&amp;CK:</b> Inspeção detalhada de payloads, credenciais capturadas e táticas de ataque.</li>"
                "</ul>"
                "<h3>Como Ligar os Nós</h3>"
                "<p>Abre o <b>Sentinela Hub</b> na máquina principal e liga qualquer nó Sentinela com:<br>"
                "<code>sentinela --hub http://&lt;ip-do-hub&gt;:8765</code></p>",
                true
            },
            {
                "sentinela-lite", "Sentinela Lite",
                "Server Watchdog", "Watchdog Servidor",
                "Ultra-lightweight passive intrusion & integrity watchdog with zero open ports for servers.",
                "Watchdog passivo ultra-leve de intrusão e integridade sem portas abertas para servidores.",
                "<h3>What is Sentinela Lite?</h3>"
                "<p>An ultra-lightweight, <b>zero-open-port passive watchdog</b> built in Rust specifically for headless Linux servers and VPS environments.</p>"
                "<h3>Key Features</h3>"
                "<ul>"
                "<li><b>Zero Attack Surface:</b> Opens no listening TCP/UDP decoy ports — purely passive monitoring.</li>"
                "<li><b>Nmap & Intrusion Watchdog:</b> Detects stealth port probes, abnormal connection bursts, and file integrity changes.</li>"
                "<li><b>Minimal Footprint:</b> Tiny RAM/CPU usage designed to run 24/7 as a background systemd service.</li>"
                "</ul>",

                "<h3>O que é o Sentinela Lite?</h3>"
                "<p>Um <b>watchdog passivo ultra-leve sem portas abertas</b> em Rust, pensado especificamente para servidores Linux e VPS.</p>"
                "<h3>Funcionalidades Principais</h3>"
                "<ul>"
                "<li><b>Zero Superfície de Ataque:</b> Não abre nenhuma porta TCP/UDP à escuta — monitorização 100% passiva.</li>"
                "<li><b>Vigilância Nmap & Integridade:</b> Deteta probes de rede, picos anómalos e alterações de integridade no sistema.</li>"
                "<li><b>Consumo Mínimo:</b> Uso residual de RAM e CPU para correr 24/7 em background como serviço systemd.</li>"
                "</ul>",
                true
            }
        };

        for (size_t i = 0; i < specs.size(); ++i) {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
            if (specs[i].linuxOnly) continue;
#endif
            ProductCard card;
            card.spec = specs[i];
            card.frame = new QFrame();
            card.frame->setObjectName("card");

            auto *row = new QHBoxLayout(card.frame);
            row->setContentsMargins(18, 14, 18, 14);
            row->setSpacing(14);

            auto *infoCol = new QVBoxLayout();
            infoCol->setSpacing(4);

            card.titleLbl = new QLabel();
            card.titleLbl->setStyleSheet("font-size: 15px; font-weight: 700; color: #ffffff;");
            card.descLbl = new QLabel();
            card.descLbl->setWordWrap(true);
            card.descLbl->setStyleSheet("font-size: 12px; color: #c0bfbc;");

            auto *metaRow = new QHBoxLayout();
            metaRow->setSpacing(12);
            card.metaLbl = new QLabel();
            card.metaLbl->setStyleSheet("font-size: 11px; color: #9a9996;");
            card.moreBtn = new QPushButton();
            card.moreBtn->setObjectName("link");
            card.moreBtn->setCursor(Qt::PointingHandCursor);
            metaRow->addWidget(card.metaLbl);
            metaRow->addWidget(card.moreBtn);
            metaRow->addStretch();

            infoCol->addWidget(card.titleLbl);
            infoCol->addWidget(card.descLbl);
            infoCol->addLayout(metaRow);

            auto *btnCol = new QVBoxLayout();
            btnCol->setSpacing(6);
            btnCol->setAlignment(Qt::AlignVCenter);

            card.openBtn = new QPushButton();
            card.openBtn->setObjectName("secondary");
            card.openBtn->setVisible(false);

            card.actionBtn = new QPushButton();
            card.actionBtn->setObjectName("primary");
            card.actionBtn->setEnabled(false);

            card.removeBtn = new QPushButton();
            card.removeBtn->setObjectName("ghost");
            card.removeBtn->setVisible(false);

            size_t cardIndex = cards.size();
            connect(card.moreBtn, &QPushButton::clicked, this, [this, cardIndex]() { showInfoDialog(cardIndex); });
            connect(card.openBtn, &QPushButton::clicked, this, [this, cardIndex]() { openCard(cardIndex); });
            connect(card.actionBtn, &QPushButton::clicked, this, [this, cardIndex]() { installCard(cardIndex); });
            connect(card.removeBtn, &QPushButton::clicked, this, [this, cardIndex]() { uninstallCard(cardIndex); });

            btnCol->addWidget(card.openBtn);
            btnCol->addWidget(card.actionBtn);
            btnCol->addWidget(card.removeBtn);

            row->addLayout(infoCol, 1);
            row->addLayout(btnCol, 0);

            root->addWidget(card.frame);
            cards.push_back(card);
        }

        progressBar = new QProgressBar();
        progressBar->setRange(0, 100);
        progressBar->setValue(0);
        progressBar->setTextVisible(false);
        progressBar->setVisible(false);
        root->addWidget(progressBar);

        root->addStretch();

        statusLbl = new QLabel();
        statusLbl->setAlignment(Qt::AlignCenter);
        statusLbl->setStyleSheet("font-size: 12px; color: #9a9996;");
        root->addWidget(statusLbl);

        setCentralWidget(central);
        net = new QNetworkAccessManager(this);

        refreshAll();
    }

private slots:
    void onLangChanged(int) {
        lang = static_cast<Lang>(langCombo->currentData().toInt());
        updateAllUi();
    }

private:
    void showInfoDialog(size_t idx) {
        const auto &c = cards[idx];
        QDialog dlg(this);
        dlg.setStyleSheet(APP_STYLESHEET);
        dlg.setWindowTitle(c.spec.name);
        dlg.resize(540, 460);

        auto *lay = new QVBoxLayout(&dlg);
        lay->setContentsMargins(22, 20, 22, 18);
        lay->setSpacing(12);

        auto *h = new QLabel(QString("%1  <span style='font-size:12px; color:#9a9996; font-weight:400;'>· %2</span>")
                                .arg(c.spec.name, lang == Lang::En ? c.spec.tagEn : c.spec.tagPt));
        h->setStyleSheet("font-size: 19px; font-weight: 700; color: #ffffff;");

        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        auto *box = new QFrame();
        box->setObjectName("card");
        auto *bl = new QVBoxLayout(box);
        bl->setContentsMargins(18, 16, 18, 16);

        auto *det = new QLabel(lang == Lang::En ? c.spec.fullHtmlEn : c.spec.fullHtmlPt);
        det->setTextFormat(Qt::RichText);
        det->setWordWrap(true);
        det->setTextInteractionFlags(Qt::TextSelectableByMouse);
        det->setStyleSheet("font-size: 12px; color: #deddda;");
        bl->addWidget(det);
        scroll->setWidget(box);

        QString repoUrl = QString("https://github.com/teizinh/%1").arg(c.spec.id);
        auto *urlLbl = new QLabel(QString("GitHub: <span style='color:#deddda;'>%1</span>").arg(repoUrl));
        urlLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        urlLbl->setStyleSheet("font-size: 12px; color: #9a9996;");

        auto *row = new QHBoxLayout();
        auto *ghBtn = new QPushButton(lang == Lang::En ? "Open GitHub ↗" : "Abrir GitHub ↗");
        ghBtn->setObjectName("primary");
        connect(ghBtn, &QPushButton::clicked, [&repoUrl]() {
            QDesktopServices::openUrl(QUrl(repoUrl));
        });

        auto *closeBtn = new QPushButton(lang == Lang::En ? "Close" : "Fechar");
        closeBtn->setObjectName("secondary");
        connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

        row->addStretch();
        row->addWidget(ghBtn);
        row->addWidget(closeBtn);

        lay->addWidget(h);
        lay->addWidget(scroll, 1);
        lay->addWidget(urlLbl);
        lay->addLayout(row);
        dlg.exec();
    }

    QString computeAssetName(const QString &prodId) {
        QString arch = QSysInfo::currentCpuArchitecture();
#if defined(Q_OS_WIN)
        return prodId + "-windows-x64.zip";
#elif defined(Q_OS_MACOS)
        return (arch.contains("arm64") || arch.contains("aarch64"))
                   ? (prodId + "-macos-arm64.tar.gz")
                   : (prodId + "-macos-x86_64.tar.gz");
#else
        return (arch.contains("arm64") || arch.contains("aarch64"))
                   ? (prodId + "-linux-arm64.tar.gz")
                   : (prodId + "-linux-x86_64.tar.gz");
#endif
    }

    void detectLocal(ProductCard &card) {
        card.assetName = computeAssetName(card.spec.id);
        card.installedPath.clear();
        card.installedVer.clear();

        QStringList candidates;
#if defined(Q_OS_WIN)
        candidates << qEnvironmentVariable("LOCALAPPDATA") + "/Sentinela/" + card.spec.id + ".exe";
#else
        QString inPath = QStandardPaths::findExecutable(card.spec.id);
        if (!inPath.isEmpty()) candidates << inPath;
        candidates << "/usr/local/bin/" + card.spec.id
                   << "/usr/bin/" + card.spec.id
                   << "/opt/" + card.spec.id + "/" + card.spec.id
                   << QDir::homePath() + "/.local/bin/" + card.spec.id
                   << QDir::homePath() + "/.cargo/bin/" + card.spec.id;
#endif
        for (const auto &p : candidates) {
            if (QFileInfo::exists(p) && QFileInfo(p).isFile()) {
                card.installedPath = p;
                QProcess proc;
                proc.start(p, {"--version"});
                if (proc.waitForFinished(1200)) {
                    card.installedVer = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
                }
                break;
            }
        }
    }

    void refreshAll() {
        setStatus(QString("%1 (%2)").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture()), "#9a9996");
        for (size_t i = 0; i < cards.size(); ++i) {
            detectLocal(cards[i]);
            cards[i].latestTag.clear();
            cards[i].downloadUrl.clear();
            cards[i].actionBtn->setEnabled(false);
            fetchReleaseFor(i);
        }
        updateAllUi();
    }

    void fetchReleaseFor(size_t idx) {
        QString url = QString("https://api.github.com/repos/teizinh/%1/releases/latest").arg(cards[idx].spec.id);
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::UserAgentHeader, "sentinela-installer/0.1.0");
        req.setRawHeader("Accept", "application/vnd.github+json");
        auto *reply = net->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, idx]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                cards[idx].latestTag = "none";
                updateAllUi();
                return;
            }
            auto obj = QJsonDocument::fromJson(reply->readAll()).object();
            cards[idx].latestTag = obj.value("tag_name").toString();
            for (const auto &v : obj.value("assets").toArray()) {
                auto a = v.toObject();
                if (a.value("name").toString() == cards[idx].assetName) {
                    cards[idx].downloadUrl = a.value("browser_download_url").toString();
                    break;
                }
            }
            cards[idx].actionBtn->setEnabled(!cards[idx].downloadUrl.isEmpty());
            updateAllUi();
        });
    }

    void updateAllUi() {
        if (lang == Lang::En) {
            setWindowTitle("Sentinela");
            subtitleLbl->setText("Select and manage your Sentinela security tools");
        } else {
            setWindowTitle("Sentinela");
            subtitleLbl->setText("Escolhe e gere as tuas ferramentas de segurança Sentinela");
        }

        for (auto &c : cards) {
            QString tag = (lang == Lang::En) ? c.spec.tagEn : c.spec.tagPt;
            c.titleLbl->setText(QString("%1  <span style='font-size:11px; color:#9a9996; font-weight:400;'>· %2</span>")
                                    .arg(c.spec.name, tag));
            c.descLbl->setText(lang == Lang::En ? c.spec.descEn : c.spec.descPt);
            c.moreBtn->setText(lang == Lang::En ? "See more ▾" : "Ver mais ▾");

            QString instTxt;
            if (c.installedPath.isEmpty()) {
                instTxt = (lang == Lang::En) ? "Not installed" : "Não instalado";
            } else {
                QString v = c.installedVer.isEmpty() ? c.installedPath : c.installedVer;
                instTxt = QString("<span style='color:#57e389;'>● %1</span>").arg(v);
            }

            QString relTxt;
            if (c.latestTag.isEmpty()) {
                relTxt = (lang == Lang::En) ? "Checking..." : "A verificar...";
            } else if (c.latestTag == "none") {
                relTxt = (lang == Lang::En) ? "No release yet" : "Sem release ainda";
            } else {
                relTxt = QString("Release %1").arg(c.latestTag);
            }
            c.metaLbl->setText(QString("%1  ·  %2").arg(instTxt, relTxt));

            if (c.latestTag == "none" || (!c.latestTag.isEmpty() && c.downloadUrl.isEmpty())) {
                c.actionBtn->setText(lang == Lang::En ? "Unavailable" : "Indisponível");
                c.actionBtn->setEnabled(false);
            } else if (c.installedPath.isEmpty()) {
                c.actionBtn->setText(lang == Lang::En ? "Install" : "Instalar");
                c.actionBtn->setEnabled(!c.downloadUrl.isEmpty());
            } else if (!c.latestTag.isEmpty() && !c.installedVer.isEmpty() && !isNewerVersion(c.latestTag, c.installedVer)) {
                c.actionBtn->setText(lang == Lang::En ? "Up to date" : "Atualizado");
                c.actionBtn->setEnabled(false);
            } else {
                c.actionBtn->setText(lang == Lang::En ? "Update" : "Atualizar");
                c.actionBtn->setEnabled(!c.downloadUrl.isEmpty());
            }

            c.openBtn->setText(lang == Lang::En ? "Open" : "Abrir");
            c.openBtn->setVisible(!c.installedPath.isEmpty());

            c.removeBtn->setText(lang == Lang::En ? "Uninstall" : "Desinstalar");
            c.removeBtn->setVisible(!c.installedPath.isEmpty());
        }
    }

    void installCard(size_t idx) {
        if (cards[idx].downloadUrl.isEmpty()) return;
        for (auto &c : cards) c.actionBtn->setEnabled(false);
        progressBar->setValue(0);
        progressBar->setVisible(true);
        setStatus((lang == Lang::En ? "Downloading " : "A descarregar ") + cards[idx].spec.name + "...", "#deddda");

        QNetworkRequest req{QUrl(cards[idx].downloadUrl)};
        req.setHeader(QNetworkRequest::UserAgentHeader, "sentinela-installer/0.1.0");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        auto *reply = net->get(req);

        connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 rec, qint64 tot) {
            if (tot > 0) progressBar->setValue(static_cast<int>((rec * 100) / tot));
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, idx]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                setStatus(reply->errorString(), "#f66151");
                progressBar->setVisible(false);
                updateAllUi();
                return;
            }
            QByteArray data = reply->readAll();
            finishInstall(idx, data);
        });
    }

    void finishInstall(size_t idx, const QByteArray &data) {
        const QString prodId = cards[idx].spec.id;
        const QString asset = cards[idx].assetName;

        QString tmpDir = QDir::tempPath() + "/sentinela-suite-inst";
        QDir(tmpDir).removeRecursively();
        QDir().mkpath(tmpDir);

        QString archivePath = tmpDir + "/" + asset;
        QFile f(archivePath);
        if (!f.open(QIODevice::WriteOnly)) {
            setStatus("Temp write error", "#f66151");
            progressBar->setVisible(false);
            updateAllUi();
            return;
        }
        f.write(data);
        f.close();

        bool extracted = false;
#if defined(Q_OS_WIN)
        extracted = QProcess::execute("powershell", {"-NoProfile", "-Command",
            QString("Expand-Archive -Path '%1' -DestinationPath '%2' -Force").arg(archivePath, tmpDir)}) == 0;
#else
        extracted = QProcess::execute("tar", {"-xzf", archivePath, "-C", tmpDir}) == 0;
#endif
        if (!extracted) {
            setStatus("Extract failed", "#f66151");
            progressBar->setVisible(false);
            updateAllUi();
            return;
        }

        QString binName =
#if defined(Q_OS_WIN)
            prodId + ".exe";
#else
            prodId;
#endif
        QString extractedBin = tmpDir + "/" + binName;
        if (!QFileInfo::exists(extractedBin)) {
            QDir td(tmpDir);
            for (const auto &sub : td.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                if (QFileInfo::exists(tmpDir + "/" + sub + "/" + binName)) {
                    extractedBin = tmpDir + "/" + sub + "/" + binName;
                    break;
                }
            }
        }
        if (!QFileInfo::exists(extractedBin)) {
            setStatus("Binary not found", "#f66151");
            progressBar->setVisible(false);
            updateAllUi();
            return;
        }

        QString dest;
#if defined(Q_OS_WIN)
        QString appDir = qEnvironmentVariable("LOCALAPPDATA") + "/Sentinela";
        QDir().mkpath(appDir);
        dest = appDir + "/" + binName;
        if (QFileInfo::exists(dest)) {
            QFile::remove(appDir + "/" + prodId + ".old.exe");
            QFile::rename(dest, appDir + "/" + prodId + ".old.exe");
        }
        if (!QFile::copy(extractedBin, dest)) {
            setStatus("Install failed", "#f66151");
            progressBar->setVisible(false);
            updateAllUi();
            return;
        }
#else
        QString userBinDir = QDir::homePath() + "/.local/bin";
        QString sysDest = "/usr/local/bin/" + prodId;
        bool sysOk = false;
        if (!QStandardPaths::findExecutable("pkexec").isEmpty()) {
            sysOk = (QProcess::execute("pkexec", {"install", "-m", "755", extractedBin, sysDest}) == 0);
        }
        if (!sysOk && !QStandardPaths::findExecutable("konsole").isEmpty()) {
            QString cmd = QString("sudo install -m 755 '%1' '%2'").arg(extractedBin, sysDest);
            sysOk = (QProcess::execute("konsole", {"-e", "bash", "-lc", cmd}) == 0) && QFileInfo::exists(sysDest);
        }
        if (sysOk) {
            dest = sysDest;
        } else {
            QDir().mkpath(userBinDir);
            dest = userBinDir + "/" + prodId;
            QFile::remove(dest);
            if (!QFile::copy(extractedBin, dest)) {
                setStatus("Install failed", "#f66151");
                progressBar->setVisible(false);
                updateAllUi();
                return;
            }
            QFile::setPermissions(dest, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner |
                                            QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
        }
#endif
        QDir(tmpDir).removeRecursively();
#ifndef Q_OS_WIN
        // Register in Linux application menu (~/.local/share/applications)
        QString appsDir = QDir::homePath() + "/.local/share/applications";
        QDir().mkpath(appsDir);
        QFile df(appsDir + "/" + prodId + ".desktop");
        if (df.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            bool isTerm = (prodId != "sentinela-hub");
            QString execCmd = isTerm ? ("sudo " + dest) : dest;
            QString content = QString(
                "[Desktop Entry]\n"
                "Type=Application\n"
                "Name=%1\n"
                "Comment=%2\n"
                "Exec=%3\n"
                "Icon=security-high\n"
                "Terminal=%4\n"
                "Categories=System;Security;\n")
                .arg(cards[idx].spec.name, cards[idx].spec.descEn, execCmd, isTerm ? "true" : "false");
            df.write(content.toUtf8());
            df.close();
            QProcess::execute("update-desktop-database", {appsDir});
        }
#endif
        progressBar->setVisible(false);
        detectLocal(cards[idx]);
        updateAllUi();
        setStatus((lang == Lang::En ? "Installed: " : "Instalado: ") + dest, "#57e389");
    }

    void openCard(size_t idx) {
        const QString &path = cards[idx].installedPath;
        const QString &prodId = cards[idx].spec.id;
        if (path.isEmpty()) return;

        bool started = false;
#if defined(Q_OS_WIN)
        if (prodId == "sentinela-hub") {
            started = QProcess::startDetached(path, {});
        } else {
            started = QProcess::startDetached("cmd.exe", {"/c", "start", "\"\"", path});
        }
#else
        if (prodId == "sentinela-hub") {
            started = QProcess::startDetached(path, {});
        } else {
            QString quoted = path;
            quoted.replace("'", "'\\''");
            QString cmd = QString("sudo '%1'").arg(quoted);
            if (!QStandardPaths::findExecutable("konsole").isEmpty()) {
                started = QProcess::startDetached("konsole", {"-e", "bash", "-lc", cmd});
            } else if (!QStandardPaths::findExecutable("x-terminal-emulator").isEmpty()) {
                started = QProcess::startDetached("x-terminal-emulator", {"-e", "bash", "-lc", cmd});
            }
        }
#endif
        setStatus(
            started ? ((lang == Lang::En ? "Launched " : "A abrir ") + cards[idx].spec.name)
                    : ((lang == Lang::En ? "Failed to open " : "Erro ao abrir ") + cards[idx].spec.name),
            started ? "#57e389" : "#f66151");
    }

    void uninstallCard(size_t idx) {
        if (cards[idx].installedPath.isEmpty()) return;
        bool removed = QFile::remove(cards[idx].installedPath);
#ifndef Q_OS_WIN
        if (!removed) {
            removed = QProcess::execute("pkexec", {"rm", "-f", cards[idx].installedPath}) == 0;
        }
        QFile::remove(QDir::homePath() + "/.local/share/applications/" + cards[idx].spec.id + ".desktop");
#endif
        detectLocal(cards[idx]);
        updateAllUi();
        setStatus(
            removed ? (lang == Lang::En ? "Uninstalled" : "Desinstalado")
                    : (lang == Lang::En ? "Uninstall failed" : "Falha ao desinstalar"),
            removed ? "#57e389" : "#f66151");
    }

    void setStatus(const QString &msg, const QString &color) {
        statusLbl->setText(msg);
        statusLbl->setStyleSheet(QString("font-size: 12px; color: %1;").arg(color));
    }

    Lang lang = Lang::En;
    std::vector<ProductCard> cards;
    QLabel *titleLbl = nullptr;
    QLabel *subtitleLbl = nullptr;
    QPushButton *githubHeaderBtn = nullptr;
    QComboBox *langCombo = nullptr;
    QProgressBar *progressBar = nullptr;
    QLabel *statusLbl = nullptr;
    QNetworkAccessManager *net = nullptr;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon::fromTheme("sentinela-installer", QIcon(QDir::homePath() + "/.local/share/icons/hicolor/scalable/apps/sentinela-installer.svg")));
    InstallerWindow win;
    win.show();
    return app.exec();
}

#include "main.moc"
