// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/GlobalPages.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "Application.h"
#include "InstanceList.h"
#include "levi/Engine.h"

// --------------------------------------------------------- LeviAccountPage

LeviAccountPage::LeviAccountPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    auto* box = new QGroupBox(tr("Microsoft Account"), this);
    auto* inner = new QVBoxLayout(box);
    m_name = new QLabel(box);
    auto font = m_name->font();
    font.setPointSize(font.pointSize() + 4);
    m_name->setFont(font);
    m_licenses = new QLabel(box);
    inner->addWidget(m_name);
    inner->addWidget(m_licenses);
    auto* buttons = new QHBoxLayout();
    m_signIn = new QPushButton(tr("Sign in"), box);
    m_signOut = new QPushButton(tr("Sign out"), box);
    m_check = new QPushButton(tr("Check again"), box);
    buttons->addWidget(m_signIn);
    buttons->addWidget(m_signOut);
    buttons->addWidget(m_check);
    buttons->addStretch();
    inner->addLayout(buttons);
    layout->addWidget(box);
    auto* note = new QLabel(tr("The account is used to download Minecraft, which it must own. In the game you sign in separately. "
                               "The account is shared with LeviLauncher."),
                            this);
    note->setWordWrap(true);
    layout->addWidget(note);
    layout->addStretch();

    connect(m_signIn, &QPushButton::clicked, this, [this] {
        Levi::runDialog(this, tr("Sign in"), { "account", "login" });
        refresh(false);
    });
    connect(m_signOut, &QPushButton::clicked, this, [this] {
        Levi::runDialog(this, tr("Sign out"), { "account", "logout" });
        refresh(false);
    });
    connect(m_check, &QPushButton::clicked, this, [this] { refresh(true); });
}

QIcon LeviAccountPage::icon() const
{
    return QIcon::fromTheme("accounts", QIcon::fromTheme("noaccount"));
}

void LeviAccountPage::openedImpl()
{
    refresh(false);
}

void LeviAccountPage::refresh(bool online)
{
    m_name->setText(tr("Loading..."));
    m_licenses->clear();
    m_signOut->setEnabled(false);
    m_check->setEnabled(false);
    QStringList args{ "account", "status" };
    if (online) {
        args << "--refresh";
    }
    Levi::request(
        this, args,
        [this](const QJsonDocument& doc) {
            const auto account = doc.object();
            const bool signedIn = account["signedIn"].toBool();
            m_name->setText(signedIn ? account["gamertag"].toString() : tr("Not signed in"));
            m_signIn->setText(signedIn ? tr("Switch account") : tr("Sign in"));
            m_signOut->setEnabled(signedIn);
            m_check->setEnabled(signedIn);
            auto text = [](const QString& license) {
                return license == "authorized"     ? tr("owned")
                       : license == "trial"        ? tr("trial")
                       : license == "not_entitled" ? tr("not owned")
                                                   : tr("could not be checked");
            };
            const auto licenses = account["licenses"].toObject();
            m_licenses->setText(signedIn ? tr("Minecraft: %1\nMinecraft Preview: %2")
                                               .arg(text(licenses["release"].toString()), text(licenses["preview"].toString()))
                                         : QString());
        },
        [this](const Levi::Error& error) {
            m_name->setText(tr("Not signed in"));
            m_licenses->setText(error.text());
        });
}

// ---------------------------------------------------------- LeviEnginePage

LeviEnginePage::LeviEnginePage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);

    auto* settings = new QGroupBox(tr("Downloads and Data"), this);
    auto* form = new QFormLayout(settings);
    auto* folder = new QHBoxLayout();
    m_dataRoot = new QLineEdit(settings);
    m_dataRoot->setReadOnly(true);
    m_dataRoot->setToolTip(tr("Existing instances, downloads and backups are not moved when you change this."));
    auto* browse = new QPushButton(tr("Browse"), settings);
    folder->addWidget(m_dataRoot);
    folder->addWidget(browse);
    form->addRow(tr("Instances and data:"), folder);
    m_mirror = new QCheckBox(tr("Download from mirrors in China"), settings);
    form->addRow(m_mirror);
    m_githubProxy = new QLineEdit(settings);
    m_githubProxy->setPlaceholderText("https://...");
    form->addRow(tr("GitHub proxy:"), m_githubProxy);
    m_hooks = new QCheckBox(tr("Let mod packages run their setup commands (asks first)"), settings);
    form->addRow(m_hooks);
    settings->setEnabled(false);
    layout->addWidget(settings);

    auto* checks = new QGroupBox(tr("This PC"), this);
    auto* checksLayout = new QVBoxLayout(checks);
    m_checks = new QTreeWidget(checks);
    m_checks->setHeaderLabels({ tr("Check"), tr("Result") });
    m_checks->setRootIsDecorated(false);
    m_checks->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    checksLayout->addWidget(m_checks);
    auto* buttons = new QHBoxLayout();
    auto* again = new QPushButton(tr("Check again"), checks);
    m_fix = new QPushButton(tr("Fix problems"), checks);
    m_fix->setEnabled(false);
    buttons->addWidget(again);
    buttons->addWidget(m_fix);
    buttons->addStretch();
    checksLayout->addLayout(buttons);
    layout->addWidget(checks, 1);

    m_version = new QLabel(this);
    layout->addWidget(m_version);

    connect(browse, &QPushButton::clicked, this, [this] {
        const auto dir = QFileDialog::getExistingDirectory(this, tr("Instances and data"), m_dataRoot->text());
        if (!dir.isEmpty()) {
            m_dataRoot->setText(QDir::toNativeSeparators(dir));
        }
    });
    connect(again, &QPushButton::clicked, this, &LeviEnginePage::runChecks);
    connect(m_fix, &QPushButton::clicked, this, &LeviEnginePage::fix);
}

QIcon LeviEnginePage::icon() const
{
    return QIcon::fromTheme("minecraft");
}

void LeviEnginePage::openedImpl()
{
    if (m_config.isEmpty()) {
        loadConfig();
        runChecks();
        Levi::request(this, { "version" }, [this](const QJsonDocument& doc) {
            m_version->setText(tr("LeviLauncher engine %1").arg(doc.object()["version"].toString()));
        });
    }
}

void LeviEnginePage::loadConfig()
{
    Levi::request(this, { "config", "list" }, [this](const QJsonDocument& doc) {
        m_config = {};
        for (const auto& value : doc.array()) {
            const auto entry = value.toObject();
            m_config[entry["key"].toString()] = entry["value"].toString();
        }
        m_dataRoot->setText(m_config["data-root"].toString());
        m_mirror->setChecked(m_config["mirror"].toString() == "on");
        m_githubProxy->setText(m_config["github-proxy"].toString());
        m_hooks->setChecked(m_config["run-hooks"].toString() == "on");
        m_dataRoot->parentWidget()->setEnabled(true);
    });
}

bool LeviEnginePage::apply()
{
    if (m_config.isEmpty()) {
        return true;
    }
    const QList<QPair<QString, QString>> values{
        { "data-root", m_dataRoot->text() },
        { "mirror", m_mirror->isChecked() ? "on" : "off" },
        { "github-proxy", m_githubProxy->text().trimmed() },
        { "run-hooks", m_hooks->isChecked() ? "on" : "off" },
    };
    for (const auto& [key, value] : values) {
        if (value == m_config[key].toString()) {
            continue;
        }
        const auto args = value.isEmpty() ? QStringList{ "config", "unset", key } : QStringList{ "config", "set", "--", key, value };
        if (!Levi::runDialog(this, displayName(), args)) {
            return false;
        }
        m_config[key] = value;
        if (key == "data-root") {
            APPLICATION->instances()->refresh();
        }
    }
    return true;
}

void LeviEnginePage::runChecks()
{
    m_checks->clear();
    m_fix->setEnabled(false);
    new QTreeWidgetItem(m_checks, { tr("Loading...") });
    Levi::request(
        this, { "doctor" },
        [this](const QJsonDocument& doc) {
            m_checks->clear();
            for (const auto& value : doc.array()) {
                const auto check = value.toObject();
                const auto status = check["status"].toString();
                if (check["check"].toString() == "webview2") {
                    continue;  // only LeviLauncher's own window needs it
                }
                const auto detail = check["detail"].toString();
                auto* item = new QTreeWidgetItem(m_checks, { check["name"].toString(), detail.isEmpty() ? tr("OK") : detail });
                item->setIcon(0, QIcon::fromTheme(status == "ok" ? "status-good" : status == "warn" ? "status-yellow" : "status-bad"));
                item->setToolTip(1, detail);
                if (status != "ok" && !check["fix"].toString().isEmpty()) {
                    m_fix->setEnabled(true);
                }
            }
        },
        [this](const Levi::Error& error) {
            m_checks->clear();
            new QTreeWidgetItem(m_checks, { tr("Error"), error.text() });
        });
}

void LeviEnginePage::fix()
{
    Levi::runDialog(this, tr("Fix problems"), { "doctor", "--fix" });
    runChecks();
}
