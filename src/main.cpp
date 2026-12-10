#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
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
#include <QSysInfo>
#include <QUrl>
#include <QVBoxLayout>
#include <vector>

enum class Lang { En, Pt };

struct ProductSpec {
    QString id;
    QString name;
    QString tagEn;
    QString tagPt;
    QString descEn;
    QString descPt;
    QString detailsEn;
    QString detailsPt;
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
    QPushButton *infoBtn = nullptr;
    QPushButton *actionBtn = nullptr;
    QPushButton *removeBtn = nullptr;
};

static const char *APP_STYLESHEET = R"(
    QMainWindow, QDialog, QWidget#root {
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
        min-width: 96px;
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
        setFixedSize(640, 540);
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
                "• Captures SYN scans, ARP spoofing, DNS/ICMP covert tunnels & credential harvesting.\n"
                "• Built-in Ratatui SOC terminal UI with MITRE ATT&CK mapping & live sockets.\n"
                "• Cross-platform: Linux (sudo / CAP_NET_RAW for raw capture), macOS & Windows.",
                "• Deteta SYN scans, ARP spoofing, túneis DNS/ICMP e roubo de credenciais.\n"
                "• Terminal SOC (Ratatui) com mapeamento MITRE ATT&CK e inspetor de sockets.\n"
                "• Multiplataforma: Linux (sudo / CAP_NET_RAW para captura raw), macOS e Windows.",
                false
            },
            {
                "sentinela-hub", "Sentinela Hub",
                "Desktop SIEM", "SIEM Desktop",
                "Native GUI to centralize multiple Sentinela nodes with 2D threat map & MITRE ATT&CK.",
                "Interface gráfica nativa para centralizar vários nós Sentinela com mapa 2D & MITRE ATT&CK.",
                "• Aggregates real-time heartbeats & incidents from multiple Sentinela nodes.\n"
                "• Interactive 2D threat map, forensic Raio-X view and multi-host correlation.\n"
                "• Connect nodes with: sentinela --hub http://<hub-ip>:8765",
                "• Agrega heartbeats e incidentes em tempo real de vários nós Sentinela.\n"
                "• Mapa de ameaças 2D interativo, Raio-X forense e correlação multi-host.\n"
                "• Liga os nós com: sentinela --hub http://<ip-do-hub>:8765",
                true
            },
            {
                "sentinela-lite", "Sentinela Lite",
                "Server Watchdog", "Watchdog Servidor",
                "Ultra-lightweight passive intrusion & integrity watchdog with zero open ports for servers.",
                "Watchdog passivo ultra-leve de intrusão e integridade sem portas abertas para servidores.",
                "• Designed for headless Linux servers and VPS with minimal footprint.\n"
                "• Zero open listening ports — passive log, integrity & intrusion monitoring.\n"
                "• Ideal for 24/7 background protection.",
                "• Feito para servidores Linux e VPS com consumo mínimo de recursos.\n"
                "• Zero portas abertas — monitorização passiva de logs, integridade e intrusão.\n"
                "• Ideal para correr em background 24/7.",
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
            card.metaLbl = new QLabel();
            card.metaLbl->setStyleSheet("font-size: 11px; color: #9a9996;");

            infoCol->addWidget(card.titleLbl);
            infoCol->addWidget(card.descLbl);
            infoCol->addWidget(card.metaLbl);

            auto *btnCol = new QVBoxLayout();
            btnCol->setSpacing(6);
            btnCol->setAlignment(Qt::AlignVCenter);

            auto *topBtns = new QHBoxLayout();
            topBtns->setSpacing(6);

            card.infoBtn = new QPushButton("?");
            card.infoBtn->setObjectName("secondary");
            card.infoBtn->setFixedWidth(34);

            card.actionBtn = new QPushButton();
            card.actionBtn->setObjectName("primary");
            card.actionBtn->setEnabled(false);

            topBtns->addWidget(card.infoBtn);
            topBtns->addWidget(card.actionBtn);

            card.removeBtn = new QPushButton();
            card.removeBtn->setObjectName("ghost");
            card.removeBtn->setVisible(false);

            size_t cardIndex = cards.size();
            connect(card.infoBtn, &QPushButton::clicked, this, [this, cardIndex]() { showInfoDialog(cardIndex); });
            connect(card.actionBtn, &QPushButton::clicked, this, [this, cardIndex]() { installCard(cardIndex); });
            connect(card.removeBtn, &QPushButton::clicked, this, [this, cardIndex]() { uninstallCard(cardIndex); });

            btnCol->addLayout(topBtns);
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
        dlg.setFixedWidth(460);

        auto *lay = new QVBoxLayout(&dlg);
        lay->setContentsMargins(22, 20, 22, 18);
        lay->setSpacing(12);

        auto *h = new QLabel(QString("%1  <span style='font-size:12px; color:#9a9996; font-weight:400;'>· %2</span>")
                                .arg(c.spec.name, lang == Lang::En ? c.spec.tagEn : c.spec.tagPt));
        h->setStyleSheet("font-size: 18px; font-weight: 700; color: #ffffff;");

        auto *box = new QFrame();
        box->setObjectName("card");
        auto *bl = new QVBoxLayout(box);
        bl->setContentsMargins(16, 14, 16, 14);
        auto *det = new QLabel(lang == Lang::En ? c.spec.detailsEn : c.spec.detailsPt);
        det->setWordWrap(true);
        det->setStyleSheet("font-size: 12px; color: #deddda; line-height: 1.45;");
        bl->addWidget(det);

        QString repoUrl = QString("https://github.com/teizinh/%1").arg(c.spec.id);
        auto *urlLbl = new QLabel(QString("GitHub: <span style='color:#deddda;'>%1</span>").arg(repoUrl));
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
        lay->addWidget(box);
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
        candidates << "/usr/local/bin/" + card.spec.id
                   << "/usr/bin/" + card.spec.id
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
            c.infoBtn->setToolTip(lang == Lang::En ? "Details & GitHub" : "Mais informações & GitHub");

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
            } else {
                c.actionBtn->setText(c.installedPath.isEmpty()
                                         ? (lang == Lang::En ? "Install" : "Instalar")
                                         : (lang == Lang::En ? "Update" : "Atualizar"));
                c.actionBtn->setEnabled(!c.downloadUrl.isEmpty());
            }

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
        if (QProcess::execute("pkexec", {"install", "-m", "755", extractedBin, sysDest}) == 0) {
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
        progressBar->setVisible(false);
        detectLocal(cards[idx]);
        updateAllUi();
        setStatus((lang == Lang::En ? "Installed: " : "Instalado: ") + dest, "#57e389");
    }

    void uninstallCard(size_t idx) {
        if (cards[idx].installedPath.isEmpty()) return;
        bool removed = QFile::remove(cards[idx].installedPath);
#ifndef Q_OS_WIN
        if (!removed) {
            removed = QProcess::execute("pkexec", {"rm", "-f", cards[idx].installedPath}) == 0;
        }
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
    InstallerWindow win;
    win.show();
    return app.exec();
}

#include "main.moc"
