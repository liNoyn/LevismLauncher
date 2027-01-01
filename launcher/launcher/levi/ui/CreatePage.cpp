// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/CreatePage.h"
#include "ui_CustomPage.h"

#include <QBoxLayout>
#include <QCheckBox>
#include <QRadioButton>
#include <QRegularExpression>

#include "ui/dialogs/NewInstanceDialog.h"

LeviCreatePage::LeviCreatePage(NewInstanceDialog* dialog, QWidget* parent)
    : QWidget(parent)
    , m_dialog(dialog)
    , m_ui(new Ui::CustomPage)
    , m_games(Levi::EngineVersionList::Kind::Game,
              { "installer", "search", "--channel=release", "--channel=preview", "--channel=beta", "--limit=0" })
{
    m_ui->setupUi(this);
    m_ui->snapshotFilter->setText(tr("Previews"));
    m_ui->alphaFilter->setText(tr("GDK"));
    m_ui->alphaFilter->setChecked(true);
    m_ui->alphaFilter->setToolTip(tr("Windows builds since late 2025. LeviLamina and its mods need these."));
    m_ui->experimentsFilter->setText(tr("UWP"));
    m_ui->experimentsFilter->setToolTip(tr("Older Windows builds. They need Developer Mode."));
    for (auto* box : { m_ui->releaseFilter, m_ui->snapshotFilter, m_ui->betaFilter, m_ui->alphaFilter, m_ui->experimentsFilter }) {
        connect(box, &QCheckBox::toggled, this, &LeviCreatePage::filterChanged);
    }
    m_onlyLoader = new QCheckBox(tr("With LeviLamina"), this);
    m_onlyLoader->setToolTip(tr("Only versions that a LeviLamina exists for."));
    if (auto* layout = m_ui->experimentsFilter->parentWidget()->layout()) {
        // Below the other filters
        std::function<QBoxLayout*(QLayout*)> find = [&](QLayout* in) -> QBoxLayout* {
            for (int i = 0; i < in->count(); ++i) {
                if (in->itemAt(i)->widget() == m_ui->experimentsFilter) {
                    return qobject_cast<QBoxLayout*>(in);
                }
                if (auto* child = in->itemAt(i)->layout()) {
                    if (auto* found = find(child)) {
                        return found;
                    }
                }
            }
            return nullptr;
        };
        if (auto* box = find(layout)) {
            box->insertWidget(box->indexOf(m_ui->experimentsFilter) + 1, m_onlyLoader);
        }
    }
    connect(m_onlyLoader, &QCheckBox::toggled, this, &LeviCreatePage::filterChanged);
    connect(m_ui->refreshBtn, &QPushButton::clicked, this, [this] { m_ui->versionList->loadList(true); });
    connect(m_ui->versionList, &VersionSelectWidget::selectedVersionChanged, this, [this](const BaseVersion::Ptr& version) {
        m_game = std::static_pointer_cast<Levi::EngineVersion>(version);
        updateLoaderList();
        suggestCurrent();
    });

    m_noLoader = new QRadioButton(tr("None"), this);
    m_leviLamina = new QRadioButton("LeviLamina", this);
    m_ui->modLoaderLayout->addWidget(m_noLoader);
    m_ui->modLoaderLayout->addWidget(m_leviLamina);
    m_noLoader->setChecked(true);
    connect(m_leviLamina, &QRadioButton::toggled, this, [this] {
        updateLoaderList();
        suggestCurrent();
    });
    connect(m_ui->loaderVersionList, &VersionSelectWidget::selectedVersionChanged, this, [this](const BaseVersion::Ptr& version) {
        m_loader = version;
        suggestCurrent();
    });
    connect(m_ui->loaderRefreshBtn, &QPushButton::clicked, this, [this] {
        if (m_loaders) {
            m_ui->loaderVersionList->loadList(true);
        }
    });
    filterChanged();
    updateLoaderList();
}

LeviCreatePage::~LeviCreatePage()
{
    // The lists are members; let the views go first.
    delete m_ui->versionList;
    delete m_ui->loaderVersionList;
    delete m_ui;
}

void LeviCreatePage::openedImpl()
{
    if (!m_initialized) {
        m_initialized = true;
        m_ui->versionList->initialize(&m_games);
    }
    suggestCurrent();
}

void LeviCreatePage::filterChanged()
{
    QStringList channels, types;
    if (m_ui->releaseFilter->isChecked()) {
        channels << "Release";
    }
    if (m_ui->snapshotFilter->isChecked()) {
        channels << "Preview";
    }
    if (m_ui->betaFilter->isChecked()) {
        channels << "Beta";
    }
    if (m_ui->alphaFilter->isChecked()) {
        types << "GDK";
    }
    if (m_ui->experimentsFilter->isChecked()) {
        types << "UWP";
    }
    const auto pattern = QString("^(%1) \\((%2)\\)$").arg(channels.isEmpty() ? "-" : channels.join('|'), types.isEmpty() ? "-" : types.join('|'));
    const bool onlyLoader = m_onlyLoader->isChecked();
    m_ui->versionList->setFilter(BaseVersionList::LeviLaminaRole,
                                 [onlyLoader](const QString& loader) { return !onlyLoader || !loader.isEmpty(); });
    m_ui->versionList->setFilter(BaseVersionList::TypeRole, Filters::regexp(QRegularExpression(pattern)));
}

void LeviCreatePage::updateLoaderList()
{
    const bool gdk = m_game && m_game->data["type"].toString() == "gdk";
    m_leviLamina->setEnabled(gdk || !m_game);
    if (m_game && !gdk && m_leviLamina->isChecked()) {
        m_noLoader->setChecked(true);  // comes back here
        return;
    }
    m_loader = nullptr;
    auto list = std::make_unique<Levi::EngineVersionList>(
        Levi::EngineVersionList::Kind::Loader,
        QStringList{ "loader", "versions", "--game=" + (m_game ? m_game->name() : QString()), "--prerelease" });
    if (m_game && gdk && m_leviLamina->isChecked()) {
        m_ui->loaderVersionList->setEmptyString(tr("No versions are currently available for Minecraft %1.").arg(m_game->name()));
        m_ui->loaderVersionList->initialize(list.get());
    } else {
        m_ui->loaderVersionList->initialize(nullptr);
        m_ui->loaderVersionList->setEmptyString(m_game ? tr("No mod loader is selected.") : tr("No Minecraft version is selected."));
        m_ui->loaderVersionList->setEmptyMode(VersionListView::String);
    }
    m_loaders = std::move(list);
}

void LeviCreatePage::suggestCurrent()
{
    if (!isOpened) {
        return;
    }
    if (!m_game || (m_leviLamina->isChecked() && !m_loader)) {
        m_dialog->setSuggestedPack();
        return;
    }
    QStringList args{ "instance", "create", "--type=" + m_game->data["type"].toString(), "--channel=" + m_game->data["channel"].toString() };
    auto name = m_game->name();
    if (m_leviLamina->isChecked()) {
        args << "--loader-version=" + m_loader->name();
        name += " LeviLamina";
    }
    args << "--" << m_game->name();
    m_dialog->setSuggestedPack(name, new Levi::CreateInstanceTask(args, m_game->data["type"].toString() == "gdk"));
    m_dialog->setSuggestedIcon("default");
}
