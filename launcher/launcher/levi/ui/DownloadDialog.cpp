// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/DownloadDialog.h"
#include "ui_ResourcePage.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "Markdown.h"
#include "levi/Engine.h"
#include "levi/ui/IconLoader.h"
#include "settings/Setting.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/widgets/PageContainer.h"
#include "ui/widgets/ProjectItem.h"

namespace Levi {

namespace {
enum Roles { IdRole = Qt::UserRole + 500, UrlRole };
constexpr int IconSize = 48;
}  // namespace

// ----------------------------------------------------------- CataloguePage

CataloguePage::CataloguePage(BedrockInstance* instance, DownloadDialog* dialog)
    : QWidget(dialog), m_instance(instance), m_ui(new Ui::ResourcePage), m_dialog(dialog), m_model(new QStandardItemModel(this))
{
    m_ui->setupUi(this);
    m_ui->searchEdit->setPlaceholderText(tr("Search"));
    m_ui->searchEdit->setClearButtonEnabled(true);
    m_ui->resourceFilterButton->hide();
    m_ui->filterWidget->hide();
    m_category = new QComboBox(this);
    m_ui->horizontalLayout->insertWidget(0, m_category);
    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 0);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(6);
    m_progress->hide();
    m_ui->verticalLayout->insertWidget(1, m_progress);

    auto* delegate = new ProjectItemDelegate(this);
    m_ui->packView->setItemDelegate(delegate);
    m_ui->packView->setModel(m_model);
    m_ui->packView->setIconSize({ IconSize, IconSize });
    m_ui->packDescription->setOpenLinks(false);
    m_ui->resourceSelectionButton->setEnabled(false);

    m_searchTimer.setSingleShot(true);
    m_searchTimer.setInterval(350);
    connect(&m_searchTimer, &QTimer::timeout, this, &CataloguePage::search);
    connect(m_ui->searchEdit, &QLineEdit::textChanged, this, [this] { m_searchTimer.start(); });
    connect(m_ui->sortByBox, &QComboBox::activated, this, &CataloguePage::search);
    connect(m_category, &QComboBox::activated, this, &CataloguePage::search);
    connect(m_ui->packView->selectionModel(), &QItemSelectionModel::currentChanged, this, &CataloguePage::currentChanged);
    connect(m_ui->packView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (value >= m_ui->packView->verticalScrollBar()->maximum() - 200) {
            loadMore();
        }
    });
    connect(m_ui->packView, &QAbstractItemView::doubleClicked, this, &CataloguePage::toggleCurrent);
    connect(delegate, &ProjectItemDelegate::checkboxClicked, this, [this](const QModelIndex& index) {
        m_ui->packView->setCurrentIndex(index);
        toggleCurrent();
    });
    connect(m_ui->resourceSelectionButton, &QPushButton::clicked, this, &CataloguePage::toggleCurrent);
    connect(m_ui->versionSelectionBox, &QComboBox::currentIndexChanged, this, &CataloguePage::updateSelectButton);
    connect(m_ui->packDescription, &QTextBrowser::anchorClicked, this, [](const QUrl& url) {
        if (url.scheme() == "https" || url.scheme() == "http") {
            DesktopServices::openUrl(url);
        }
    });
}

CataloguePage::~CataloguePage()
{
    delete m_ui;
}

void CataloguePage::retranslate()
{
    m_ui->retranslateUi(this);
}

void CataloguePage::openedImpl()
{
    updateSelectButton();
    if (m_page == 0 && !m_loading) {
        search();
    }
    m_ui->searchEdit->setFocus();
}

void CataloguePage::addSorts(const QList<QPair<QString, QString>>& sorts)
{
    for (const auto& [label, key] : sorts) {
        m_ui->sortByBox->addItem(tr("Sort by: %1").arg(label), key);
    }
}

QString CataloguePage::sort() const
{
    return m_ui->sortByBox->currentData().toString();
}

void CataloguePage::search()
{
    delete m_searchScope;
    m_searchScope = new QObject(this);
    m_model->clear();
    m_ui->packDescription->clear();
    m_ui->versionSelectionBox->clear();
    m_page = 0;
    m_loading = false;
    m_atEnd = false;
    loadMore();
}

void CataloguePage::loadMore()
{
    if (m_loading || m_atEnd || m_searchScope == nullptr) {
        return;
    }
    m_loading = true;
    m_progress->show();
    request(
        m_searchScope, searchCommand(m_ui->searchEdit->text().trimmed(), m_page + 1),
        [this](const QJsonDocument& doc) {
            m_loading = false;
            m_progress->hide();
            ++m_page;
            const auto items = parseSearch(doc);
            m_atEnd = items.size() < PageSize;
            const bool first = m_model->rowCount() == 0;
            for (const auto& entry : items) {
                auto* item = new QStandardItem(entry.title);
                item->setEditable(false);
                item->setData(entry.title, UserDataTypes::TITLE);
                item->setData(entry.description, UserDataTypes::DESCRIPTION);
                item->setData(false, UserDataTypes::INSTALLED);
                item->setData(m_selected.contains(entry.id) ? Qt::Checked : Qt::Unchecked, Qt::CheckStateRole);
                item->setData(entry.id, IdRole);
                item->setData(entry.url, UrlRole);
                item->setData(QIcon::fromTheme("screenshot-placeholder"), Qt::DecorationRole);
                item->setSizeHint({ 0, IconSize + 10 });
                m_model->appendRow(item);
                loadIcon(entry);
            }
            if (first && m_model->rowCount() > 0) {
                m_ui->packView->setCurrentIndex(m_model->index(0, 0));
            } else if (first) {
                m_ui->packDescription->setHtml(tr("Nothing found."));
            }
        },
        [this](const Error& error) {
            m_loading = false;
            m_atEnd = true;
            m_progress->hide();
            m_ui->packDescription->setPlainText(error.text());
        });
}

void CataloguePage::loadIcon(const Item& entry)
{
    loadPicture(this, entry.iconUrl, entry.fallbackIconUrl, IconSize * 2, [this, id = entry.id](const QPixmap& pixmap) {
        for (int row = 0; row < m_model->rowCount(); ++row) {
            if (auto* item = m_model->item(row); item->data(IdRole).toString() == id) {
                item->setData(QIcon(pixmap), Qt::DecorationRole);
            }
        }
    });
}

bool CataloguePage::isCurrent(const QString& id) const
{
    return m_ui->packView->currentIndex().data(IdRole).toString() == id;
}

void CataloguePage::currentChanged()
{
    const auto index = m_ui->packView->currentIndex();
    m_ui->versionSelectionBox->clear();
    updateSelectButton();
    if (!index.isValid()) {
        return;
    }
    m_ui->packDescription->setHtml(tr("Loading..."));
    loadDetails({ index.data(IdRole).toString(), index.data(UserDataTypes::TITLE).toString(),
                  index.data(UserDataTypes::DESCRIPTION).toString(), {}, index.data(UrlRole).toString() });
}

void CataloguePage::showDetails(const QString& id, const QString& html, const QList<QPair<QString, QString>>& versions)
{
    if (!isCurrent(id)) {
        return;
    }
    if (!html.isNull()) {
        m_ui->packDescription->flush();
        m_ui->packDescription->setHtml(html);
    }
    if (!versions.isEmpty()) {
        m_ui->versionSelectionBox->clear();
        for (const auto& [name, versionId] : versions) {
            m_ui->versionSelectionBox->addItem(name, versionId);
        }
        if (const auto selected = m_selected.constFind(id); selected != m_selected.constEnd()) {
            m_ui->versionSelectionBox->setCurrentIndex(m_ui->versionSelectionBox->findData(selected->versionId));
        }
    }
    updateSelectButton();
}

void CataloguePage::updateSelectButton()
{
    const auto index = m_ui->packView->currentIndex();
    const auto selected = m_selected.constFind(index.data(IdRole).toString());
    const bool isSelected = selected != m_selected.constEnd() && selected->versionId == m_ui->versionSelectionBox->currentData().toString();
    m_ui->resourceSelectionButton->setText(isSelected ? tr("Deselect for download") : tr("Select for download"));
    m_ui->resourceSelectionButton->setEnabled(index.isValid() && m_ui->versionSelectionBox->currentIndex() >= 0);
}

void CataloguePage::toggleCurrent()
{
    auto* item = m_model->itemFromIndex(m_ui->packView->currentIndex());
    if (item == nullptr) {
        return;
    }
    const auto id = item->data(IdRole).toString();
    const auto* box = m_ui->versionSelectionBox;
    const auto versionId = box->currentData().toString();
    if (const auto selected = m_selected.constFind(id);
        selected != m_selected.constEnd() && (box->currentIndex() < 0 || selected->versionId == versionId)) {
        m_selected.erase(selected);
    } else if (box->currentIndex() >= 0) {
        m_selected[id] = { id, item->data(UserDataTypes::TITLE).toString(), versionId, box->currentText() };
    }
    item->setData(m_selected.contains(id) ? Qt::Checked : Qt::Unchecked, Qt::CheckStateRole);
    updateSelectButton();
    m_dialog->selectionChanged();
}

// -------------------------------------------------------- ModCataloguePage

ModCataloguePage::ModCataloguePage(BedrockInstance* instance, DownloadDialog* dialog) : CataloguePage(instance, dialog)
{
    addSorts({ { tr("Relevance"), "relevance" }, { tr("Popularity"), "stars" }, { tr("Last Updated"), "updated" } });
    m_category->addItem(tr("All"), QString());
    m_category->addItem(tr("Mods"), "mod");
    m_category->addItem(tr("Add-ons"), "addon");
    m_category->addItem(tr("Worlds"), "world");
    m_category->addItem(tr("Modpacks"), "modpack");
}

QStringList ModCataloguePage::searchCommand(const QString& words, int page) const
{
    QStringList args{ "mod", "search", "-i", m_instance->info().name, QString("--limit=%1").arg(PageSize), QString("--page=%1").arg(page) };
    if (!sort().isEmpty() && sort() != "relevance") {
        args << "--sort=" + sort();
    }
    if (const auto category = m_category->currentData().toString(); !category.isEmpty()) {
        args << "--category=" + category;
    }
    if (!words.isEmpty()) {
        args << "--" << words;
    }
    return args;
}

QList<CataloguePage::Item> ModCataloguePage::parseSearch(const QJsonDocument& doc) const
{
    QList<Item> out;
    for (const auto& value : doc.array()) {
        const auto mod = value.toObject();
        out << Item{ mod["id"].toString(), mod["name"].toString(), mod["description"].toString(),
                     mod["icon"].toString(), mod["projectUrl"].toString(), ownerPicture(mod["id"].toString()) };
    }
    return out;
}

void ModCataloguePage::loadDetails(const Item& item)
{
    const auto header = QString("<h2><a href=\"%1\">%2</a></h2><p>%3</p><hr>")
                            .arg(item.url.toHtmlEscaped(), item.title.toHtmlEscaped(), item.description.toHtmlEscaped());
    showDetails(item.id, header, {});
    request(
        this, { "mod", "show", "-i", m_instance->info().name, "--", item.id },
        [this, id = item.id](const QJsonDocument& doc) {
            const auto mod = doc.object();
            const auto game = mod["instance"].toObject()["gameVersion"].toString(m_instance->info().gameVersion);
            const auto installed = mod["instance"].toObject()["installedVersion"].toString();
            QList<QPair<QString, QString>> fitting, others;
            for (const auto& value : mod["versions"].toArray()) {
                const auto version = value.toObject();
                const auto number = version["version"].toString();
                QStringList games;
                for (const auto& g : version["gameVersions"].toArray()) {
                    games << g.toString();
                }
                auto label = number;
                if (!games.isEmpty()) {
                    label += QString(" (%1)").arg(games.mid(0, 3).join(", "));
                }
                if (number == installed) {
                    label += tr(" [installed]");
                }
                (games.contains(game) ? fitting : others) << QPair(label, number);
            }
            showDetails(id, {}, fitting + others);
        },
        [this, id = item.id, header](const Error& error) { showDetails(id, header + error.text().toHtmlEscaped(), {}); });
    request(this, { "mod", "show", "--readme", "--", item.id }, [this, id = item.id, header](const QJsonDocument& doc) {
        showDetails(id, header + markdownToHTML(doc.object()["readme"].toString()), {});
    });
}

QStringList ModCataloguePage::installCommand(const Selection& selection) const
{
    return { "mod", "install", "-i", m_instance->info().name, "--", selection.id + '@' + selection.versionId };
}

// ---------------------------------------------------------- CurseForgePage

CurseForgePage::CurseForgePage(BedrockInstance* instance, DownloadDialog* dialog) : CataloguePage(instance, dialog)
{
    addSorts({ { tr("Featured"), "featured" },
               { tr("Popularity"), "popularity" },
               { tr("Last Updated"), "updated" },
               { tr("Newest"), "created" },
               { tr("Total Downloads"), "downloads" } });
    m_category->addItem(tr("All"), QString());
    request(this, { "curseforge", "categories" }, [this](const QJsonDocument& doc) {
        for (const auto& value : doc.array()) {
            const auto category = value.toObject();
            if (category["isClass"].toBool()) {
                m_category->addItem(category["name"].toString(), QString::number(category["id"].toInteger()));
            }
        }
    });
}

QStringList CurseForgePage::searchCommand(const QString& words, int page) const
{
    QStringList args{ "curseforge", "search", QString("--limit=%1").arg(PageSize), QString("--page=%1").arg(page) };
    if (!sort().isEmpty()) {
        args << "--sort=" + sort();
    }
    if (const auto category = m_category->currentData().toString(); !category.isEmpty()) {
        args << "--class=" + category;
    }
    if (!words.isEmpty()) {
        args << "--" << words;
    }
    return args;
}

QList<CataloguePage::Item> CurseForgePage::parseSearch(const QJsonDocument& doc) const
{
    QList<Item> out;
    for (const auto& value : doc.object()["items"].toArray()) {
        const auto project = value.toObject();
        out << Item{ QString::number(project["id"].toInteger()), project["name"].toString(), project["summary"].toString(),
                     project["logo"].toString(), project["url"].toString() };
    }
    return out;
}

void CurseForgePage::loadDetails(const Item& item)
{
    const auto header = QString("<h2><a href=\"%1\">%2</a></h2><p>%3</p><hr>")
                            .arg(item.url.toHtmlEscaped(), item.title.toHtmlEscaped(), item.description.toHtmlEscaped());
    showDetails(item.id, header, {});
    request(
        this, { "curseforge", "show", "--files", "--description", "--", item.id },
        [this, id = item.id, header](const QJsonDocument& doc) {
            const auto project = doc.object();
            QList<QPair<QString, QString>> files;
            for (const auto& value : project["files"].toArray()) {
                const auto file = value.toObject();
                if (!file["downloadable"].toBool()) {
                    continue;
                }
                QStringList games;
                for (const auto& g : file["gameVersions"].toArray()) {
                    games << g.toString();
                }
                files << QPair(QString("%1 (%2)").arg(file["name"].toString(), games.mid(0, 3).join(", ")),
                               QString::number(file["id"].toInteger()));
            }
            const auto text = project["description"].toString().toHtmlEscaped().replace('\n', "<br>");
            showDetails(id, header + text, files);
        },
        [this, id = item.id, header](const Error& error) { showDetails(id, header + error.text().toHtmlEscaped(), {}); });
}

QStringList CurseForgePage::installCommand(const Selection& selection) const
{
    QStringList args{ "curseforge", "install", "-i", m_instance->info().name };
    if (const auto player = m_instance->settings()->getOrRegisterSetting("LeviPlayer", "")->get().toString(); !player.isEmpty()) {
        args << "-p" << player;
    }
    return args << "--file=" + selection.versionId << "--" << selection.id;
}

// ---------------------------------------------------------- DownloadDialog

DownloadDialog::DownloadDialog(BedrockInstance* instance, const QString& page, QWidget* parent)
    : QDialog(parent), m_instance(instance), m_buttons(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(dialogTitle());
    setWindowIcon(QIcon::fromTheme("new"));
    resize(1000, 680);
    if (instance->info().type == "gdk") {
        m_pages << new ModCataloguePage(instance, this);
    }
    if (HasCurseForge) {
        m_pages << new CurseForgePage(instance, this);
    }

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_container = new PageContainer(this, page, this);
    m_container->layout()->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_container);
    m_buttons->setContentsMargins(0, 0, 6, 6);
    m_container->addButtons(m_buttons);
    auto* ok = m_buttons->button(QDialogButtonBox::Ok);
    ok->setText(tr("Review and confirm"));
    ok->setAutoDefault(false);
    m_buttons->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
    m_buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(m_buttons, &QDialogButtonBox::accepted, this, &DownloadDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &DownloadDialog::reject);
    selectionChanged();

    const auto geometry = APPLICATION->settings()->get("ModDownloadGeometry").toString();
    if (!geometry.isEmpty()) {
        restoreGeometry(QByteArray::fromBase64(geometry.toUtf8()));
    }
    connect(this, &QDialog::finished, this,
            [this] { APPLICATION->settings()->set("ModDownloadGeometry", QString::fromUtf8(saveGeometry().toBase64())); });
}

QList<BasePage*> DownloadDialog::getPages()
{
    return { m_pages.begin(), m_pages.end() };
}

int DownloadDialog::selectedCount() const
{
    int count = 0;
    for (const auto* page : m_pages) {
        count += static_cast<int>(page->selections().size());
    }
    return count;
}

void DownloadDialog::selectionChanged()
{
    m_buttons->button(QDialogButtonBox::Ok)->setEnabled(selectedCount() > 0);
}

void DownloadDialog::accept()
{
    QStringList names;
    for (const auto* page : m_pages) {
        for (const auto& selection : page->selections()) {
            names << QString("%1 - %2").arg(selection.name, selection.versionName);
        }
    }
    if (CustomMessageBox::selectable(this, tr("Confirm download"),
                                     tr("Install into \"%1\"? What they depend on is installed too.").arg(m_instance->info().name) + "\n\n" +
                                         names.join('\n'),
                                     QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
            ->exec() != QMessageBox::Yes) {
        return;
    }
    bool allInstalled = true;
    bool copied = false;  // one way back from everything chosen here
    for (const auto* page : m_pages) {
        for (const auto& selection : page->selections()) {
            auto command = page->installCommand(selection);
            if (command.first() == "mod" && !copied) {
                command = keepingMods(command);
                copied = true;
            }
            allInstalled &= runDialog(this, tr("Installing %1").arg(selection.name), command);
        }
    }
    if (allInstalled) {
        QDialog::accept();
    }
}

void DownloadDialog::reject()
{
    if (const int count = selectedCount(); count > 0) {
        if (CustomMessageBox::selectable(this, tr("Confirmation Needed"),
                                         tr("You have %n selected resources.\nAre you sure you want to close this dialog?", "", count),
                                         QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                ->exec() != QMessageBox::Yes) {
            return;
        }
    }
    QDialog::reject();
}

}  // namespace Levi
