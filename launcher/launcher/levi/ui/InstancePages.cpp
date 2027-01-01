// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/InstancePages.h"
#include "ui_ExternalResourcesPage.h"

#include <QCheckBox>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <utility>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "icons/IconList.h"
#include "levi/Engine.h"
#include "levi/ui/Dialogs.h"
#include "levi/ui/DownloadDialog.h"
#include "levi/ui/IconLoader.h"
#include "minecraft/launch/MinecraftTarget.h"
#include "settings/Setting.h"
#include "ui/dialogs/CustomMessageBox.h"

namespace Levi {

namespace {

enum Roles { ItemRole = Qt::UserRole + 1, SortKeyRole };

QString dateText(const QString& iso)
{
    const auto date = QDateTime::fromString(iso, Qt::ISODateWithMs);
    return date.isValid() ? QLocale().toString(date.toLocalTime(), QLocale::ShortFormat) : QString();
}

ListPage::Column text(const QString& title, const QString& key, bool stretch = false)
{
    return { title, [key](const QJsonObject& o) { return o[key].toString(); }, {}, stretch };
}

ListPage::Column date(const QString& title, const QString& key)
{
    return { title, [key](const QJsonObject& o) { return dateText(o[key].toString()); },
             [key](const QJsonObject& o) { return QDateTime::fromString(o[key].toString(), Qt::ISODateWithMs); } };
}

ListPage::Column sizeColumn(const QString& title, const QString& key)
{
    return { title,
             [key](const QJsonObject& o) { return o.contains(key) ? QLocale().formattedDataSize(o[key].toInteger()) : QString(); },
             [key](const QJsonObject& o) { return o[key].toInteger(); } };
}

ListPage::Column hidden(ListPage::Column column)
{
    column.hidden = true;
    return column;
}

/// An image file, or the icon of the theme.
QIcon fileIcon(const QString& file, const QString& fallback)
{
    if (const QPixmap pixmap(file); !file.isEmpty() && !pixmap.isNull()) {
        return pixmap;
    }
    return QIcon::fromTheme(fallback);
}

/// github.com/owner/repo of a mod, or nothing.
QString packageId(const QJsonObject& mod)
{
    return mod["package"].toObject()["id"].toString().section('#', 0, 0);
}

QUrl homepage(const QJsonObject& mod)
{
    if (const auto id = packageId(mod); id.startsWith("github.com/")) {
        return QUrl("https://" + id);
    }
    const QUrl url(mod["homepage"].toString());
    return url.scheme().startsWith("http") ? url : QUrl();
}

QString authorOf(const QJsonObject& mod)
{
    const auto author = mod["mods"].toArray().first().toObject()["author"].toString();
    return author.isEmpty() ? packageId(mod).section('/', 1, 1) : author;
}

}  // namespace

// ---------------------------------------------------------------- ListPage

ListPage::ListPage(BedrockInstance* instance, QWidget* parent)
    : QMainWindow(parent)
    , m_instance(instance)
    , m_ui(new Ui::ExternalResourcesPage)
    , m_model(new QStandardItemModel(this))
    , m_filter(new QSortFilterProxyModel(this))
{
    m_ui->setupUi(this);

    m_filter->setSourceModel(m_model);
    m_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_filter->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_filter->setSortRole(SortKeyRole);
    m_filter->setFilterKeyColumn(-1);
    m_ui->treeView->setModel(m_filter);
    m_ui->treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ui->treeView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_ui->treeView->viewport()->installEventFilter(this);
    m_ui->treeView->installEventFilter(this);

    connect(m_ui->filterEdit, &QLineEdit::textChanged, m_filter, &QSortFilterProxyModel::setFilterFixedString);
    connect(m_ui->actionAddItem, &QAction::triggered, this, &ListPage::browseFiles);
    connect(m_ui->treeView, &QAbstractItemView::doubleClicked, this, [this] { itemActivated(); });
    connect(m_ui->treeView, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        auto* menu = m_ui->actionsToolbar->createContextMenu(this, tr("Context menu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(m_ui->treeView->viewport()->mapToGlobal(pos));
    });
    connect(m_ui->treeView->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        const auto items = selectedItems();
        if (items.size() == 1) {
            m_ui->frame->setName(itemName(items.first()));
            m_ui->frame->setDescription(itemDescription(items.first()));
        } else {
            m_ui->frame->clear();
        }
        updateCounts();
        updateActions();
    });
    connect(m_model, &QStandardItemModel::itemChanged, this, [this](QStandardItem* item) {
        if (!m_filling && item->isCheckable() && m_onChecked) {
            m_onChecked(item->data(ItemRole).toJsonObject(), item->checkState() == Qt::Checked);
        }
    });
    connect(m_instance, &BaseInstance::runningStatusChanged, this, [this] { updateActions(); });
}

ListPage::~ListPage()
{
    delete m_ui;
}

void ListPage::retranslate()
{
    m_ui->retranslateUi(this);
}

void ListPage::setup()
{
    QStringList titles;
    for (const auto& column : columns()) {
        titles << column.title;
    }
    m_model->setHorizontalHeaderLabels(titles);
    auto* header = m_ui->treeView->header();
    header->setStretchLastSection(false);
    const auto list = columns();
    for (int i = 0; i < list.size(); ++i) {
        header->setSectionResizeMode(i, list[i].stretch ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    }
    const auto setting = APPLICATION->settings()->getOrRegisterSetting("LeviHiddenColumns_" + id(), "")->get().toString();
    for (int i = m_nameColumn + 1; i < list.size(); ++i) {
        header->setSectionHidden(i, setting.isEmpty() ? list[i].hidden : setting.contains(QString(",%1,").arg(i)));
    }
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QWidget::customContextMenuRequested, this, &ListPage::showHeaderMenu);
    if (m_iconOf) {
        m_ui->treeView->setIconSize({ m_iconSize, m_iconSize });
    }
    showMessage({});
    m_ui->treeView->sortByColumn(m_nameColumn, Qt::AscendingOrder);
    m_ui->frame->clear();
    updateActions();
}

void ListPage::openedImpl()
{
    reload();
}

QStringList scopeOf(BedrockInstance* instance)
{
    QStringList scope{ "-i", instance->info().name };
    const auto player = instance->settings()->getOrRegisterSetting("LeviPlayer", "")->get().toString();
    if (!player.isEmpty()) {
        scope << "-p" << player;
    }
    return scope;
}

QStringList ListPage::withInstance(QStringList args) const
{
    return addFlags(std::move(args), scopeOf(m_instance));
}

void ListPage::reload()
{
    if (m_loading) {
        m_reloadAgain = true;
        return;
    }
    if (const auto items = knownItems()) {
        showItems(QJsonDocument(*items));
        return;
    }
    m_loading = true;
    if (m_model->rowCount() == 0) {
        showMessage(tr("Loading..."));
    }
    auto done = [this] {
        m_loading = false;
        if (std::exchange(m_reloadAgain, false)) {
            reload();
        }
    };
    request(
        this, listArgs(),
        [this, done](const QJsonDocument& doc) {
            showItems(doc);
            done();
        },
        [this, done](const Error& error) {
            m_loading = false;
            if (error.code == "ERR_PLAYER_REQUIRED" || error.code == "ERR_PLAYER_NOT_FOUND") {
                if (isOpened && choosePlayer(this, m_instance)) {
                    reload();
                    return;
                }
            }
            showItems({});
            showMessage(error.text().section('\n', 0, 0));
            done();
        });
}

bool choosePlayer(QWidget* parent, BedrockInstance* instance)
{
    auto setting = instance->settings()->getOrRegisterSetting("LeviPlayer", "");
    setting->reset();
    QJsonDocument doc;
    if (!requestSync({ "player", "list", "-i", instance->info().name }, &doc, nullptr)) {
        return false;
    }
    QStringList labels, ids;
    for (const auto& value : doc.array()) {
        const auto player = value.toObject();
        const auto tag = player["gamertag"].toString();
        ids << player["id"].toString();
        labels << ListPage::tr("%1 - %n world(s)", "", player["worlds"].toInt()).arg(tag.isEmpty() ? ids.last() : tag);
    }
    if (ids.size() < 2) {
        return false;
    }
    bool ok = false;
    const auto label = QInputDialog::getItem(parent, ListPage::tr("Player"), ListPage::tr("Whose data do you want to see?"), labels, 0, false, &ok);
    if (!ok) {
        return false;
    }
    setting->set(ids.value(labels.indexOf(label)));
    return true;
}

void ListPage::showItems(const QJsonDocument& doc)
{
    m_filling = true;
    const auto selected = selectedKeys("path") + selectedKeys("ref");
    m_model->removeRows(0, m_model->rowCount());
    const auto list = columns();
    for (const auto& value : doc.array()) {
        const auto object = value.toObject();
        QList<QStandardItem*> row;
        for (const auto& column : list) {
            const auto label = column.text(object);
            auto* item = new QStandardItem(label);
            item->setEditable(false);
            if (column.icon) {
                item->setIcon(column.icon(object));
            }
            item->setData(column.sortKey ? column.sortKey(object) : QVariant(label), SortKeyRole);
            row << item;
        }
        row.first()->setData(object, ItemRole);
        if (m_checked) {
            row.first()->setCheckable(true);
            row.first()->setCheckState(m_checked(object) ? Qt::Checked : Qt::Unchecked);
            if (m_nameColumn > 0) {
                row.first()->setData(m_checked(object) ? 0 : 1, SortKeyRole);
            }
            if (!m_onChecked) {
                row.first()->setFlags(row.first()->flags() & ~Qt::ItemIsUserCheckable);
            }
        }
        if (m_iconOf) {
            row[m_nameColumn]->setIcon(m_iconOf(object));
        }
        m_model->appendRow(row);
        if (m_iconUrls) {
            const auto urls = m_iconUrls(object);
            loadPicture(this, urls.value(0), urls.value(1), m_iconSize * 2,
                        [this, ref = object["ref"]](const QPixmap& pixmap) {
                            for (int r = 0; r < m_model->rowCount(); ++r) {
                                if (m_model->item(r)->data(ItemRole).toJsonObject()["ref"] == ref) {
                                    m_filling = true;
                                    m_model->item(r, m_nameColumn)->setIcon(QIcon(pixmap));
                                    m_filling = false;
                                }
                            }
                        });
        }
        const auto key = object["path"].toString(object["ref"].toString());
        if (!key.isEmpty() && selected.contains(key)) {
            m_ui->treeView->selectionModel()->select(m_filter->mapFromSource(row.first()->index()),
                                                     QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
    }
    m_filling = false;
    if (preselects() && !m_ui->treeView->selectionModel()->hasSelection() && m_filter->rowCount() > 0) {
        m_ui->treeView->setCurrentIndex(m_filter->index(0, 0));
    }
    updateCounts();
    updateActions();
}

void ListPage::updateCounts()
{
    showMessage({});
    if (!countsItems() || !updateExtraInfo) {
        return;
    }
    const int installed = m_model->rowCount();
    const auto selected = m_ui->treeView->selectionModel()->selectedRows().size();
    if (!m_checked) {
        updateExtraInfo(id(), selected > 1 ? tr(" (%1 installed, %2 selected)").arg(installed).arg(selected)
                                           : tr(" (%1 installed)").arg(installed));
        return;
    }
    int enabled = 0;
    for (int row = 0; row < installed; ++row) {
        enabled += m_model->item(row)->checkState() == Qt::Checked ? 1 : 0;
    }
    updateExtraInfo(id(), selected > 1 ? tr(" (%1 installed, %2 enabled, %3 selected)").arg(installed).arg(enabled).arg(selected)
                                       : tr(" (%1 installed, %2 enabled)").arg(installed).arg(enabled));
}

void ListPage::showMessage(const QString& text)
{
    m_ui->counts->setText(text);
    m_ui->counts->setVisible(!text.isEmpty());
}

void ListPage::arrange(const QList<QAction*>& top, const QList<QAction*>& bottom)
{
    auto* bar = m_ui->actionsToolbar;
    bar->reset();
    for (auto* action : top) {
        if (action != nullptr) {
            bar->addAction(action);
        } else {
            bar->addSeparator();
        }
    }
    for (auto* action : bottom) {
        bar->addAction(action);
    }
    if (!bottom.isEmpty()) {
        bar->insertSpacer(bottom.first());
    }
}

QAction* ListPage::newAction(const QString& text, const QString& tip, std::function<void()> slot)
{
    auto* action = new QAction(text, this);
    action->setToolTip(tip);
    connect(action, &QAction::triggered, this, std::move(slot));
    return action;
}

QAction* ListPage::newRefreshAction()
{
    return newAction(tr("Refresh"), {}, [this] { reload(); });
}

void ListPage::showHeaderMenu(const QPoint& pos)
{
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    auto* header = m_ui->treeView->header();
    const auto list = columns();
    for (int i = m_nameColumn + 1; i < list.size(); ++i) {
        auto* action = menu->addAction(list[i].title);
        action->setCheckable(true);
        action->setChecked(!header->isSectionHidden(i));
        connect(action, &QAction::toggled, this, [this, header, i](bool shown) {
            header->setSectionHidden(i, !shown);
            QStringList hidden;
            for (int column = 0; column < header->count(); ++column) {
                if (header->isSectionHidden(column)) {
                    hidden << QString::number(column);
                }
            }
            APPLICATION->settings()->getOrRegisterSetting("LeviHiddenColumns_" + id(), "")->set("," + hidden.join(',') + ",");
        });
    }
    menu->popup(header->mapToGlobal(pos));
}

QList<QJsonObject> ListPage::selectedItems() const
{
    QList<QJsonObject> out;
    for (const auto& index : m_ui->treeView->selectionModel()->selectedRows()) {
        out << index.data(ItemRole).toJsonObject();
    }
    return out;
}

QStringList ListPage::selectedKeys(const QString& key) const
{
    QStringList out;
    for (const auto& item : selectedItems()) {
        if (const auto value = item[key].toString(); !value.isEmpty()) {
            out << value;
        }
    }
    return out;
}

QString ListPage::itemDescription(const QJsonObject& item) const
{
    return item["description"].toString();
}

bool ListPage::runAndReload(const QString& title, QStringList args)
{
    const bool ok = runDialog(this, title, withInstance(std::move(args)));
    reload();
    APPLICATION->instances()->refresh();
    return ok;
}

bool ListPage::confirm(const QString& title, const QString& text)
{
    return CustomMessageBox::selectable(this, title, text, QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
               ->exec() == QMessageBox::Yes;
}

void ListPage::browseFiles()
{
    const auto filter = tr("%1 files").arg(displayName()) + QString(" (%1)").arg(filePatterns().join(' '));
    const auto files =
        QFileDialog::getOpenFileNames(this, tr("Select files to add"), APPLICATION->settings()->get("DownloadsDir").toString(), filter);
    if (!files.isEmpty()) {
        addFiles(files);
    }
}

QStringList ListPage::localFiles(const QMimeData* data) const
{
    QStringList out;
    for (const auto& url : data->urls()) {
        if (url.isLocalFile() && QDir::match(filePatterns(), QFileInfo(url.toLocalFile()).fileName())) {
            out << url.toLocalFile();
        }
    }
    return out;
}

bool ListPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_ui->treeView->viewport()) {
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            auto* drag = static_cast<QDropEvent*>(event);
            if (!localFiles(drag->mimeData()).isEmpty()) {
                drag->setDropAction(Qt::CopyAction);
                drag->accept();
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            auto* drop = static_cast<QDropEvent*>(event);
            if (const auto files = localFiles(drop->mimeData()); !files.isEmpty()) {
                drop->setDropAction(Qt::CopyAction);
                drop->accept();
                // Let the drag end before a dialog opens.
                QMetaObject::invokeMethod(this, [this, files] { addFiles(files); }, Qt::QueuedConnection);
                return true;
            }
        }
    } else if (watched == m_ui->treeView && event->type() == QEvent::KeyPress) {
        const auto key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Delete && m_ui->actionRemoveItem->isEnabled()) {
            m_ui->actionRemoveItem->trigger();
            return true;
        }
        if (key == Qt::Key_F5) {
            reload();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// ------------------------------------------------------------- VersionPage

VersionPage::VersionPage(BedrockInstance* instance, QWidget* parent) : ListPage(instance, parent)
{
    m_checked = [](const QJsonObject&) { return true; };
    m_iconOf = [](const QJsonObject&) { return QIcon::fromTheme("status-good"); };
    m_iconSize = 16;
    for (auto* action : { m_ui->actionAddItem, m_ui->actionRemoveItem, m_ui->actionEnableItem, m_ui->actionDisableItem,
                          m_ui->actionViewHomepage }) {
        action->setEnabled(false);
        action->setShortcut({});
    }
    m_changeVersion = newAction(tr("Change Version"), tr("Change version of the selected package."), [this] { installLoader(); });
    m_remove = newAction(tr("Remove"), tr("Remove the mod loader. The mods stay but no longer load."), [this] {
        if (confirm(tr("Remove LeviLamina"), tr("Remove LeviLamina from \"%1\"? Mods that need it will no longer load.")
                                                 .arg(m_instance->info().name))) {
            runAndReload(tr("Remove LeviLamina"), keepingMods({ "loader", "remove", "--yes" }));
        }
    });
    m_installLoader = newAction(tr("Install Loader"), tr("Install the LeviLamina mod loader."), [this] { installLoader(); });
    m_register = newAction(tr("Register with Windows"),
                           tr("Make Windows start this instance as Minecraft, for example for invites and links."), [this] {
                               runDialog(this, tr("Register with Windows"), { "instance", "register", m_instance->info().name });
                               APPLICATION->instances()->refresh();
                           });
    m_unregister = newAction(tr("Unregister"), tr("Release the registration with Windows. The game data is kept."), [this] {
        runDialog(this, tr("Unregister"), { "instance", "unregister", m_instance->info().name });
        APPLICATION->instances()->refresh();
    });
    arrange({ m_changeVersion, m_remove, nullptr, m_installLoader, nullptr, m_register, m_unregister, nullptr, m_ui->actionViewFolder },
            { newRefreshAction() });
    connect(m_ui->actionViewFolder, &QAction::triggered, this, [this] { DesktopServices::openPath(m_instance->gameRoot()); });
    connect(m_instance, &BaseInstance::propertiesChanged, this, [this] {
        updateActions();
        if (isOpened) {
            reload();
        }
    });
    setup();
}

QIcon VersionPage::icon() const
{
    return APPLICATION->icons()->getIcon(m_instance->iconKey());
}

std::optional<QJsonArray> VersionPage::knownItems() const
{
    const auto& info = m_instance->info();
    QJsonArray items{ QJsonObject{ { "id", "game" }, { "name", "Minecraft Bedrock" }, { "version", info.gameVersion }, { "order", 0 } } };
    if (!info.loaderVersion.isEmpty()) {
        items << QJsonObject{ { "id", "loader" }, { "name", "LeviLamina" }, { "version", info.loaderVersion }, { "order", 1 } };
    }
    return items;
}

QList<ListPage::Column> VersionPage::columns() const
{
    return { { tr("Name"), [](const QJsonObject& o) { return o["name"].toString(); },
               [](const QJsonObject& o) { return o["order"].toInt(); }, true },
             text(tr("Version"), "version") };
}

void VersionPage::updateActions()
{
    const bool idle = !m_instance->isRunning();
    const bool gdk = m_instance->info().type == "gdk";
    const bool hasLoader = !m_instance->info().loaderVersion.isEmpty();
    m_installLoader->setEnabled(idle && gdk && !hasLoader);
    const bool loaderSelected = selectedKeys("id").contains("loader");
    m_changeVersion->setEnabled(idle && gdk && loaderSelected);
    m_remove->setEnabled(idle && hasLoader && loaderSelected);
    m_register->setEnabled(idle && !m_instance->info().registered);
    m_unregister->setEnabled(idle && m_instance->info().registered);
}

QString VersionPage::itemDescription(const QJsonObject& item) const
{
    if (item["id"].toString() == "game") {
        return tr("%1 build, %2 channel").arg(m_instance->typeName(), m_instance->channelName());
    }
    return tr("Mod loader");
}

void VersionPage::itemActivated()
{
    if (selectedKeys("id").contains("loader") && m_changeVersion->isEnabled()) {
        installLoader();
    }
}

void VersionPage::installLoader()
{
    const auto version = chooseLoaderVersion(this, m_instance->info().name);
    if (!version.isEmpty()) {
        runAndReload(tr("Install LeviLamina"), keepingMods({ "loader", "install", version }));
    }
}

// ---------------------------------------------------------------- ModsPage

ModsPage::ModsPage(BedrockInstance* instance, QWidget* parent) : ListPage(instance, parent)
{
    m_checked = [](const QJsonObject& mod) { return mod["enabled"].toBool(); };
    m_onChecked = [this](const QJsonObject& mod, bool on) { setEnabled({ mod["ref"].toString() }, on); };
    m_iconOf = [](const QJsonObject& mod) { return fileIcon(mod["icon"].toString(), "loadermods"); };
    m_iconUrls = [](const QJsonObject& mod) {
        if (!mod["icon"].toString().isEmpty() || packageId(mod).isEmpty()) {
            return QStringList();
        }
        return QStringList{ mod["iconUrl"].toString(), ownerPicture(packageId(mod)) };
    };
    m_nameColumn = 1;

    m_ui->actionDownloadItem->setText(tr("Download Mods"));
    m_ui->actionDownloadItem->setToolTip(tr("Download LeviLamina mods from the catalogue."));
    m_changeVersion = newAction(tr("Change Version"), tr("Install another version of the selected mod."), [this] { changeVersion(); });
    m_exportList = newAction(tr("Export List"), tr("Save the list of mods to a file."), [this] { exportList(); });
    m_copies = newAction(tr("Go Back"), tr("Bring the mods back to how they were before a change."), [this] {
        if (ModCopiesDialog(m_instance, this).exec() == QDialog::Accepted) {
            reload();
            APPLICATION->instances()->refresh();
        }
    });
    m_lock = newAction(tr("Lock Updates"), tr("Keep the selected mods at their version."), [this] { setLocked(true); });
    m_unlock = newAction(tr("Unlock Updates"), tr("Update the selected mods again."), [this] { setLocked(false); });
    arrange({ m_ui->actionDownloadItem, m_ui->actionUpdateItem, m_changeVersion, m_lock, m_unlock, m_ui->actionAddItem, nullptr, m_ui->actionRemoveItem,
              m_ui->actionEnableItem, m_ui->actionDisableItem, nullptr, m_ui->actionViewHomepage, m_exportList, m_copies },
            { m_ui->actionViewFolder });

    connect(m_ui->actionDownloadItem, &QAction::triggered, this, [this] {
        DownloadDialog dialog(m_instance, "mods", this);
        dialog.exec();
        reload();
        APPLICATION->instances()->refresh();
    });
    connect(m_ui->actionUpdateItem, &QAction::triggered, this, &ModsPage::checkUpdates);
    connect(m_ui->actionEnableItem, &QAction::triggered, this, [this] { setEnabled(selectedKeys("ref"), true); });
    connect(m_ui->actionDisableItem, &QAction::triggered, this, [this] { setEnabled(selectedKeys("ref"), false); });
    connect(m_ui->actionRemoveItem, &QAction::triggered, this, [this] {
        const auto refs = selectedKeys("ref");
        if (!refs.isEmpty() && confirm(tr("Confirm Removal"), tr("Remove these mods?") + "\n\n" + selectedKeys("name").join('\n'))) {
            runAndReload(tr("Remove"), keepingMods(QStringList{ "mod", "remove", "--yes", "--" } + refs));
        }
    });
    connect(m_ui->actionViewHomepage, &QAction::triggered, this, [this] {
        for (const auto& mod : selectedItems()) {
            if (const auto page = homepage(mod); page.isValid()) {
                DesktopServices::openUrl(page);
            }
        }
    });
    connect(m_ui->actionViewFolder, &QAction::triggered, this, [this] { DesktopServices::openPath(m_instance->modsRoot(), true); });
    setup();
}

QIcon ModsPage::icon() const
{
    return QIcon::fromTheme("loadermods");
}

QList<ListPage::Column> ModsPage::columns() const
{
    return { { QString(), [](const QJsonObject&) { return QString(); } },
             text(tr("Name"), "name", true),
             { tr("Version"),
               [](const QJsonObject& o) { return o["version"].toString(); },
               {},
               false,
               false,
               [](const QJsonObject& o) {
                   // A pixmap, which is not enlarged to the size of the mod icons
                   return o["locked"].toBool() ? QIcon(QIcon::fromTheme("status-locked").pixmap(16)) : QIcon();
               } },
             date(tr("Last Modified"), "modified"),
             { tr("Provider"), [](const QJsonObject& o) { return o["source"].toString() == "local" ? tr("Local") : tr("LeviMC"); } },
             hidden(sizeColumn(tr("Size"), "size")),
             hidden({ tr("Latest"), [](const QJsonObject& o) { return o["outdated"].toBool() ? o["latest"].toString() : QString(); } }),
             hidden({ tr("Author"), authorOf }) };
}

void ModsPage::updateActions()
{
    const bool idle = !m_instance->isRunning();
    const auto items = selectedItems();
    bool canEnable = false, canDisable = false, hasPage = false, canLock = false, canUnlock = false;
    for (const auto& mod : items) {
        canEnable |= mod["state"].toString() != "on";
        canDisable |= mod["state"].toString() != "off";
        hasPage |= homepage(mod).isValid();
        canUnlock |= mod["locked"].toBool();
        canLock |= !mod["locked"].toBool() && !packageId(mod).isEmpty();
    }
    const bool gdk = m_instance->info().type == "gdk";
    m_ui->actionDownloadItem->setEnabled(idle && gdk);
    m_ui->actionUpdateItem->setEnabled(idle && gdk);
    m_ui->actionAddItem->setEnabled(idle);
    m_ui->actionRemoveItem->setEnabled(idle && !items.isEmpty());
    m_ui->actionEnableItem->setEnabled(idle && canEnable);
    m_ui->actionDisableItem->setEnabled(idle && canDisable);
    m_ui->actionViewHomepage->setEnabled(hasPage);
    m_lock->setEnabled(gdk && canLock);
    m_unlock->setEnabled(gdk && canUnlock);
    m_changeVersion->setEnabled(idle && gdk && items.size() == 1 && !packageId(items.first()).isEmpty());
}

QStringList ModsPage::filePatterns() const
{
    return { "*.mcmod", "*.zip", "*.dll", "*.toml", "*.mcmodpack" };
}

void ModsPage::addFiles(const QStringList& files)
{
    runAndReload(tr("Add mods"), keepingMods(QStringList{ "mod", "import", "--" } + files));
}

QString ModsPage::itemDescription(const QJsonObject& item) const
{
    QStringList lines;
    if (const auto text = item["description"].toString(); !text.isEmpty()) {
        lines << text;
    }
    if (const auto author = authorOf(item); !author.isEmpty()) {
        lines << tr("Author: %1").arg(author);
    }
    if (const auto id = packageId(item); !id.isEmpty()) {
        lines << id;
    }
    for (const auto& value : item["mods"].toArray()) {
        const auto mod = value.toObject();
        lines << tr("Folder: %1, type: %2").arg(mod["folder"].toString(), mod["type"].toString());
    }
    return lines.join('\n');
}

void ModsPage::setEnabled(const QStringList& refs, bool enabled)
{
    if (!refs.isEmpty()) {
        runAndReload(enabled ? tr("Enable") : tr("Disable"), QStringList{ "mod", enabled ? "enable" : "disable", "--" } + refs);
    }
}

void ModsPage::checkUpdates()
{
    QJsonDocument doc;
    auto refs = selectedKeys("ref");
    if (!runDialog(this, tr("Check for Updates"), withInstance({ "mod", "list", "--outdated", "--refresh" }), &doc)) {
        return;
    }
    QStringList names, outdated;
    for (const auto& value : doc.array()) {
        const auto mod = value.toObject();
        const auto ref = mod["ref"].toString();
        if (refs.isEmpty() || refs.contains(ref)) {
            outdated << ref;
            names << QString("%1: %2 → %3").arg(mod["name"].toString(), mod["version"].toString(), mod["latest"].toString());
        }
    }
    if (outdated.isEmpty()) {
        CustomMessageBox::selectable(this, tr("No updates found."), tr("All mods are up to date."), QMessageBox::Information)->exec();
        return;
    }
    if (CustomMessageBox::selectable(this, tr("Check for Updates"), tr("Update these mods?") + "\n\n" + names.join('\n'),
                                     QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
            ->exec() == QMessageBox::Yes) {
        runAndReload(tr("Update"), keepingMods(QStringList{ "mod", "update", "--yes", "--" } + outdated));
    }
}

void ModsPage::setLocked(bool locked)
{
    QStringList refs;
    for (const auto& mod : selectedItems()) {
        if (mod["locked"].toBool() != locked && !packageId(mod).isEmpty()) {
            refs << mod["ref"].toString();
        }
    }
    if (!refs.isEmpty()) {
        runAndReload(locked ? tr("Lock Updates") : tr("Unlock Updates"), QStringList{ "mod", locked ? "lock" : "unlock", "--" } + refs);
    }
}

void ModsPage::changeVersion()
{
    const auto mod = selectedItems().value(0);
    const auto id = packageId(mod);
    QJsonDocument doc;
    if (!runDialog(this, tr("Change Version"), withInstance({ "mod", "show", "--", id }), &doc)) {
        return;
    }
    QStringList versions;
    for (const auto& value : doc.object()["versions"].toArray()) {
        versions << value.toObject()["version"].toString();
    }
    if (versions.isEmpty()) {
        return;
    }
    bool ok = false;
    const int current = std::max(0, static_cast<int>(versions.indexOf(mod["version"].toString())));
    const auto version = QInputDialog::getItem(this, tr("Change Version"), mod["name"].toString(), versions, current, false, &ok);
    if (ok && version != mod["version"].toString()) {
        runAndReload(tr("Change Version"), keepingMods({ "mod", "install", "--", id + "@" + version }));
    }
}

void ModsPage::exportList()
{
    QString kind;
    auto path = QFileDialog::getSaveFileName(this, tr("Export List"), QDir::home().filePath(m_instance->info().name + " mods.md"),
                                             "Markdown (*.md);;Text (*.txt);;CSV (*.csv)", &kind);
    if (path.isEmpty()) {
        return;
    }
    QStringList lines;
    const bool csv = path.endsWith(".csv", Qt::CaseInsensitive);
    const bool markdown = path.endsWith(".md", Qt::CaseInsensitive);
    auto quoted = [](QString text) { return '"' + text.replace('"', "\"\"") + '"'; };
    if (csv) {
        lines << "name,version,author,url";
    }
    for (int row = 0; row < m_ui->treeView->model()->rowCount(); ++row) {
        const auto mod = m_ui->treeView->model()->index(row, 0).data(ItemRole).toJsonObject();
        const auto name = mod["name"].toString(), version = mod["version"].toString(), url = homepage(mod).toString();
        if (csv) {
            lines << QStringList{ quoted(name), quoted(version), quoted(authorOf(mod)), quoted(url) }.join(',');
        } else if (markdown) {
            lines << (url.isEmpty() ? QString("- %1 %2").arg(name, version) : QString("- [%1](%3) %2").arg(name, version, url));
        } else {
            lines << QString("%1 %2").arg(name, version);
        }
    }
    if (const auto written = FS::write(path, lines.join('\n').toUtf8() + '\n'); !written) {
        CustomMessageBox::selectable(this, tr("Error"), written.error(), QMessageBox::Critical)->exec();
    }
}

// --------------------------------------------------------------- PacksPage

PacksPage::PacksPage(BedrockInstance* instance, Kind kind, QWidget* parent) : ListPage(instance, parent), m_kind(kind)
{
    m_iconOf = [](const QJsonObject& pack) { return fileIcon(pack["icon"].toString(), "resourcepacks"); };
    m_ui->actionDownloadItem->setText(tr("Download Packs"));
    m_ui->actionDownloadItem->setToolTip(tr("Download packs and add-ons from CurseForge."));
    const auto first = HasCurseForge ? QList<QAction*>{ m_ui->actionDownloadItem } : QList<QAction*>{};
    m_useInWorld = newAction(tr("Use in World"), tr("Choose which packs a world uses."), [this] { useInWorld(); });
    if (kind == Kind::Resource) {
        // The global resources of the player, as in the settings of the game
        m_checked = [](const QJsonObject& pack) { return pack["enabled"].toBool(); };
        m_onChecked = [this](const QJsonObject& pack, bool on) { setEnabled({ pack["path"].toString() }, on); };
        m_nameColumn = 1;
        arrange(first + QList<QAction*>{ m_ui->actionAddItem, nullptr, m_ui->actionRemoveItem, m_ui->actionEnableItem,
                                         m_ui->actionDisableItem, nullptr, m_useInWorld },
                { m_ui->actionViewFolder });
        connect(m_ui->actionEnableItem, &QAction::triggered, this, [this] { setEnabled(selectedKeys("path"), true); });
        connect(m_ui->actionDisableItem, &QAction::triggered, this, [this] { setEnabled(selectedKeys("path"), false); });
    } else if (kind == Kind::Behavior) {
        arrange(first + QList<QAction*>{ m_ui->actionAddItem, nullptr, m_ui->actionRemoveItem, nullptr, m_useInWorld },
                { m_ui->actionViewFolder });
    } else {
        arrange(first + QList<QAction*>{ m_ui->actionAddItem, nullptr, m_ui->actionRemoveItem }, { m_ui->actionViewFolder });
    }

    connect(m_ui->actionDownloadItem, &QAction::triggered, this, [this] {
        DownloadDialog dialog(m_instance, "curseforge", this);
        dialog.exec();
        reload();
    });
    connect(m_ui->actionRemoveItem, &QAction::triggered, this, [this] {
        const auto ids = selectedKeys("id");
        if (!ids.isEmpty() && confirm(tr("Confirm Removal"), tr("Permanently delete these packs?") + "\n\n" + selectedKeys("name").join('\n'))) {
            runAndReload(tr("Remove"), QStringList{ "pack", "remove", "--yes", "--" } + ids);
        }
    });
    connect(m_ui->actionViewFolder, &QAction::triggered, this,
            [this] { runDialog(this, tr("View Folder"), withInstance({ "instance", "path", m_instance->info().name, folderKind(), "--open" })); });
    setup();
}

QString PacksPage::kindName() const
{
    return m_kind == Kind::Resource ? "resource" : m_kind == Kind::Behavior ? "behavior" : "skin";
}

QString PacksPage::folderKind() const
{
    return kindName() + "-packs";
}

QString PacksPage::id() const
{
    return kindName() + "packs";
}

QString PacksPage::displayName() const
{
    return m_kind == Kind::Resource ? tr("Resource Packs") : m_kind == Kind::Behavior ? tr("Behavior Packs") : tr("Skin Packs");
}

QIcon PacksPage::icon() const
{
    return QIcon::fromTheme(m_kind == Kind::Resource ? "resourcepacks" : m_kind == Kind::Behavior ? "datapacks" : "skins",
                            QIcon::fromTheme("resourcepacks"));
}

QStringList PacksPage::listArgs() const
{
    QStringList args{ "pack", "list", "--size", "--kind", kindName() };
    if (m_kind == Kind::Resource) {
        args << "--active";
    }
    return withInstance(args);
}

QList<ListPage::Column> PacksPage::columns() const
{
    QList<Column> list{ text(tr("Name"), "name", true), text(tr("Version"), "version"), text(tr("Minimum Game Version"), "minEngineVersion"),
                        date(tr("Last Modified"), "modified"), hidden(sizeColumn(tr("Size"), "size")) };
    if (m_kind == Kind::Resource) {
        list.prepend({ QString(), [](const QJsonObject&) { return QString(); } });
    }
    return list;
}

void PacksPage::updateActions()
{
    const bool idle = !m_instance->isRunning();
    m_ui->actionDownloadItem->setEnabled(idle);
    m_ui->actionAddItem->setEnabled(idle);
    m_ui->actionRemoveItem->setEnabled(idle && !selectedItems().isEmpty());
    bool canEnable = false, canDisable = false;
    for (const auto& pack : selectedItems()) {
        canEnable |= pack.contains("enabled") && !pack["enabled"].toBool();
        canDisable |= pack["enabled"].toBool();
    }
    m_ui->actionEnableItem->setEnabled(idle && canEnable);
    m_ui->actionDisableItem->setEnabled(idle && canDisable);
    m_useInWorld->setEnabled(idle);
}

void PacksPage::setEnabled(const QStringList& paths, bool enabled)
{
    if (!paths.isEmpty()) {
        runAndReload(enabled ? tr("Enable") : tr("Disable"), QStringList{ "pack", enabled ? "enable" : "disable", "--" } + paths);
    }
}

void PacksPage::useInWorld()
{
    QJsonDocument doc;
    if (!runDialog(this, tr("Use in World"), withInstance({ "world", "list" }), &doc)) {
        return;
    }
    QStringList names, ids;
    for (const auto& value : doc.array()) {
        const auto world = value.toObject();
        ids << world["id"].toString();
        // Names need not be unique
        names << QString("%1  (%2)").arg(world["name"].toString(), ids.last());
    }
    if (names.isEmpty()) {
        CustomMessageBox::selectable(this, tr("Use in World"), tr("There are no worlds yet."), QMessageBox::Information)->exec();
        return;
    }
    bool ok = false;
    const auto name = QInputDialog::getItem(this, tr("Use in World"), tr("World:"), names, 0, false, &ok);
    if (ok) {
        const auto index = names.indexOf(name);
        WorldPacksDialog(scopeOf(m_instance), ids[index], doc.array()[index].toObject()["name"].toString(), this).exec();
    }
}

void PacksPage::addFiles(const QStringList& files)
{
    runAndReload(tr("Add packs"), QStringList{ "pack", "import", "--" } + files);
}

// -------------------------------------------------------------- WorldsPage

namespace {

QString gameMode(const QJsonObject& world)
{
    if (world["hardcore"].toBool()) {
        return WorldsPage::tr("Hardcore");
    }
    const auto type = world["gameType"].toString();
    return type == "0"                  ? WorldsPage::tr("Survival")
           : type == "1"                ? WorldsPage::tr("Creative")
           : type == "2"                ? WorldsPage::tr("Adventure")
           : type == "3" || type == "6" ? WorldsPage::tr("Spectator")
                                        : QString();
}

QDateTime lastPlayed(const QJsonObject& world)
{
    const auto seconds = world["lastPlayed"].toInteger();
    return seconds > 0 ? QDateTime::fromSecsSinceEpoch(seconds)
                       : QDateTime::fromString(world["modified"].toString(), Qt::ISODateWithMs).toLocalTime();
}

}  // namespace

WorldsPage::WorldsPage(BedrockInstance* instance, QWidget* parent) : ListPage(instance, parent)
{
    m_iconOf = [](const QJsonObject& world) { return fileIcon(world["iconPath"].toString(), "unknown_server"); };
    m_iconSize = 64;
    m_ui->filterEdit->hide();
    m_ui->actionAddItem->setText(tr("Add"));
    m_ui->actionRemoveItem->setText(tr("Delete"));
    m_join = newAction(tr("Join"), tr("Start the game and open the selected world."), [this] { join(); });
    m_duplicate = newAction(tr("Copy"), tr("Copy the selected world inside this instance."), [this] { duplicate(); });
    m_resetIcon = newAction(tr("Reset Icon"), tr("Remove world icon to make the game re-generate it on next load."), [this] { resetIcon(); });
    m_copySeed = newAction(tr("Copy Seed"), {}, [this] { QApplication::clipboard()->setText(selectedKeys("seed").value(0)); });
    m_settings = newAction(tr("World Settings"), tr("Change game rules and other settings stored in level.dat."), [this] { openSettings(); });
    m_rename = newAction(tr("Rename"), tr("Change the name of the world."), [this] { rename(); });
    m_copy = newAction(tr("Copy to Instance"), tr("Copy the selected worlds to another instance."), [this] { copyTo(); });
    m_export = newAction(tr("Export"), tr("Save the selected worlds as .mcworld files."), [this] { exportWorlds(); });
    m_packs = newAction(tr("Packs"), tr("Turn the packs of the selected world on and off."), [this] {
        const auto world = selectedItems().value(0);
        WorldPacksDialog(scopeOf(m_instance), world["id"].toString(), world["name"].toString(), this).exec();
    });
    arrange({ m_ui->actionAddItem, nullptr, m_join, m_rename, m_duplicate, m_ui->actionRemoveItem, m_packs, m_settings, m_copy, m_export, m_resetIcon,
              nullptr, m_copySeed },
            { newRefreshAction(), m_ui->actionViewFolder });

    connect(m_ui->actionRemoveItem, &QAction::triggered, this, [this] {
        const auto ids = selectedKeys("id");
        if (!ids.isEmpty() && confirm(tr("Confirm Deletion"), tr("Permanently delete these worlds? This cannot be undone.") + "\n\n" +
                                                                  selectedKeys("name").join('\n'))) {
            runAndReload(tr("Remove"), QStringList{ "world", "remove", "--yes", "--" } + ids);
        }
    });
    connect(m_ui->actionViewFolder, &QAction::triggered, this,
            [this] { runDialog(this, tr("View Folder"), withInstance({ "instance", "path", m_instance->info().name, "worlds", "--open" })); });
    setup();
    m_ui->treeView->sortByColumn(2, Qt::DescendingOrder);
}

QIcon WorldsPage::icon() const
{
    return QIcon::fromTheme("worlds");
}

QList<ListPage::Column> WorldsPage::columns() const
{
    return { { tr("Name"), [](const QJsonObject& o) { return plainName(o["name"].toString()); }, {}, true },
             { tr("Game Mode"), gameMode },
             { tr("Last Played"), [](const QJsonObject& o) { return QLocale().toString(lastPlayed(o), QLocale::ShortFormat); },
               [](const QJsonObject& o) { return lastPlayed(o); } },
             sizeColumn(tr("Size"), "size"),
             hidden(text(tr("Folder"), "id")) };
}

void WorldsPage::updateActions()
{
    const bool idle = !m_instance->isRunning();
    const auto count = selectedItems().size();
    m_ui->actionAddItem->setEnabled(idle);
    m_ui->actionRemoveItem->setEnabled(idle && count > 0);
    m_settings->setEnabled(idle && count == 1);
    m_join->setEnabled(idle && count == 1);
    m_packs->setEnabled(idle && count == 1);
    m_duplicate->setEnabled(idle && count == 1);
    m_resetIcon->setEnabled(idle && !selectedKeys("iconPath").isEmpty());
    m_copySeed->setEnabled(count == 1 && !selectedKeys("seed").isEmpty());
    m_rename->setEnabled(idle && count == 1);
    m_copy->setEnabled(idle && count > 0);
    m_export->setEnabled(idle && count > 0);
}

void WorldsPage::addFiles(const QStringList& files)
{
    runAndReload(tr("Add worlds"), QStringList{ "import", "--" } + files);
}

void WorldsPage::itemActivated()
{
    if (m_join->isEnabled()) {
        join();
    }
}

void WorldsPage::join()
{
    auto target = std::make_shared<MinecraftTarget>();
    target->world = selectedKeys("id").value(0);
    APPLICATION->launch(m_instance, LaunchMode::Normal, target);
}

void WorldsPage::duplicate()
{
    const auto world = selectedItems().value(0);
    bool ok = false;
    const auto name = QInputDialog::getText(this, tr("Copy World"), tr("Enter a new name for the copy."), QLineEdit::Normal,
                                            world["name"].toString(), &ok)
                          .trimmed();
    if (ok && !name.isEmpty()) {
        runAndReload(tr("Copy World"), { "world", "duplicate", "--", world["id"].toString(), name });
    }
}

void WorldsPage::resetIcon()
{
    for (const auto& path : selectedKeys("iconPath")) {
        if (!QFile::remove(path)) {
            CustomMessageBox::selectable(this, tr("Error"), tr("Could not remove %1.").arg(path), QMessageBox::Critical)->exec();
        }
    }
    reload();
}

void WorldsPage::openSettings()
{
    const auto items = selectedItems();
    if (items.size() != 1 || !m_settings->isEnabled()) {
        return;
    }
    WorldSettingsDialog dialog(withInstance({}), items.first()["id"].toString(), items.first()["name"].toString(), this);
    if (dialog.exec() == QDialog::Accepted) {
        reload();
    }
}

void WorldsPage::rename()
{
    const auto item = selectedItems().value(0);
    bool ok = false;
    const auto name =
        QInputDialog::getText(this, tr("World name"), tr("Enter a new world name."), QLineEdit::Normal, item["name"].toString(), &ok)
            .trimmed();
    if (ok && !name.isEmpty() && name != item["name"].toString()) {
        runAndReload(tr("Rename"), { "world", "rename", "--", item["id"].toString(), name });
    }
}

void WorldsPage::exportWorlds()
{
    const auto dir = QFileDialog::getExistingDirectory(this, tr("Export"), QDir::homePath());
    if (!dir.isEmpty()) {
        runDialog(this, tr("Export"), withInstance(QStringList{ "world", "export", "-o", dir, "--" } + selectedKeys("id")));
    }
}

void WorldsPage::copyTo()
{
    const auto target = chooseInstance(this, tr("Copy to Instance"), m_instance);
    if (!target.isEmpty()) {
        runDialog(this, tr("Copy to Instance"), withInstance(QStringList{ "world", "copy", "--to", target, "--" } + selectedKeys("id")));
    }
}

// ------------------------------------------------------------- BackupsPage

BackupsPage::BackupsPage(BedrockInstance* instance, QWidget* parent) : ListPage(instance, parent)
{
    auto* create = new QAction(tr("Create Backup"), this);
    create->setToolTip(tr("Back up the game data and the mods of this instance."));
    connect(create, &QAction::triggered, this,
            [this] { runAndReload(tr("Create Backup"), { "backup", "create", m_instance->info().name }); });
    m_restore = new QAction(tr("Restore"), this);
    m_restore->setToolTip(tr("Put the selected backup back into this instance."));
    connect(m_restore, &QAction::triggered, this, &BackupsPage::restore);
    arrange({ create, nullptr, m_restore, m_ui->actionRemoveItem }, { newRefreshAction(), m_ui->actionViewFolder });

    connect(m_ui->actionRemoveItem, &QAction::triggered, this, [this] {
        const auto paths = selectedKeys("path");
        if (paths.isEmpty() || !confirm(tr("Confirm Deletion"), tr("Delete %n backup(s)?", "", static_cast<int>(paths.size())))) {
            return;
        }
        for (const auto& path : paths) {
            // To the recycle bin only: a backup is not deleted for good here.
            if (!FS::trash(path)) {
                CustomMessageBox::selectable(this, tr("Error"), tr("Could not move %1 to the recycle bin.").arg(path), QMessageBox::Critical)
                    ->exec();
            }
        }
        reload();
    });
    connect(m_ui->actionViewFolder, &QAction::triggered, this, [this] {
        const auto path = selectedKeys("path").value(0);
        if (!path.isEmpty()) {
            DesktopServices::openPath(QFileInfo(path).absolutePath());
        }
    });
    setup();
    m_ui->treeView->sortByColumn(0, Qt::DescendingOrder);
}

QIcon BackupsPage::icon() const
{
    return QIcon::fromTheme("export");
}

QStringList BackupsPage::listArgs() const
{
    return { "backup", "list", m_instance->info().name };
}

QList<ListPage::Column> BackupsPage::columns() const
{
    return { date(tr("Created"), "created"),
             { tr("Content"),
               [](const QJsonObject& o) {
                   if (o["kind"].toString() == "world") {
                       return tr("World: %1").arg(o["world"].toString());
                   }
                   QStringList scopes;
                   for (const auto& scope : o["scopes"].toArray()) {
                       scopes << (scope.toString() == "mods" ? tr("Mods") : tr("Game data"));
                   }
                   return scopes.isEmpty() ? tr("Instance") : scopes.join(", ");
               },
               {},
               true },
             text(tr("Game Version"), "gameVersion"),
             sizeColumn(tr("Size"), "size") };
}

QString BackupsPage::itemName(const QJsonObject& item) const
{
    return QFileInfo(item["path"].toString()).fileName();
}

void BackupsPage::updateActions()
{
    const auto items = selectedItems();
    m_restore->setEnabled(!m_instance->isRunning() && items.size() == 1 && items.first()["kind"].toString() == "instance");
    m_ui->actionRemoveItem->setEnabled(!items.isEmpty());
    m_ui->actionViewFolder->setEnabled(!items.isEmpty());
}

void BackupsPage::restore()
{
    const auto path = selectedKeys("path").value(0);
    QMessageBox box(QMessageBox::Warning, tr("Restore"),
                    tr("Restore this backup into \"%1\"?\n\nWhere the backup and the instance both have a different version of the same "
                       "world, pack, mod or file, which one should stay?")
                        .arg(m_instance->info().name),
                    QMessageBox::Cancel, this);
    auto* backup = box.addButton(tr("Take the backup"), QMessageBox::AcceptRole);
    auto* current = box.addButton(tr("Keep the current one"), QMessageBox::AcceptRole);
    box.exec();
    if (box.clickedButton() == backup || box.clickedButton() == current) {
        runAndReload(tr("Restore"), { "backup", "restore", m_instance->info().name, path, "--yes", "--prefer",
                                      box.clickedButton() == backup ? "backup" : "current" });
    }
}

// -------------------------------------------------------- GameSettingsPage

GameSettingsPage::GameSettingsPage(BedrockInstance* instance, QWidget* parent) : QWidget(parent), m_instance(instance)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 6, 0);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    m_form = new QWidget(this);
    auto* form = new QVBoxLayout(m_form);
    form->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_form, 1);

    auto* data = new QGroupBox(tr("Game Data"), m_form);
    auto* dataLayout = new QVBoxLayout(data);
    m_ownData = new QCheckBox(tr("Keep worlds and settings inside this instance"), data);
    m_ownData->setToolTip(tr("When off, the instance uses the shared Minecraft data of this PC."));
    dataLayout->addWidget(m_ownData);
    form->addWidget(data);

    auto* start = new QGroupBox(tr("Launch"), m_form);
    auto* startLayout = new QFormLayout(start);
    m_console = new QCheckBox(tr("Open the game's debug console"), start);
    m_editor = new QCheckBox(tr("Start in editor mode"), start);
    m_args = new QLineEdit(start);
    startLayout->addRow(m_console);
    startLayout->addRow(m_editor);
    startLayout->addRow(tr("Launch arguments:"), m_args);
    form->addWidget(start);

    auto* env = new QGroupBox(tr("Environment Variables"), m_form);
    auto* envLayout = new QVBoxLayout(env);
    m_env = new QPlainTextEdit(env);
    m_env->setPlaceholderText(tr("NAME=value, one per line"));
    envLayout->addWidget(m_env);
    form->addWidget(env, 1);

    m_form->setEnabled(false);
}

QIcon GameSettingsPage::icon() const
{
    return QIcon::fromTheme("minecraft");
}

void GameSettingsPage::openedImpl()
{
    load();
}

void GameSettingsPage::load()
{
    m_form->setEnabled(false);
    m_loaded = {};
    m_status->setText(tr("Loading..."));
    request(
        this, { "instance", "show", m_instance->info().name },
        [this](const QJsonDocument& doc) {
            const auto o = doc.object();
            const bool gdk = o["type"].toString() == "gdk";
            const bool running = m_instance->isRunning();
            m_loaded = running ? QJsonObject() : o;
            m_status->setText(running ? tr("Close the game to change its settings.") : QString());
            m_status->setVisible(running);
            m_form->setEnabled(!running);
            m_ownData->setChecked(o["isolated"].toBool());
            m_ownData->setEnabled(o["isolationSupported"].toBool());
            m_console->setChecked(o["console"].toBool());
            m_editor->setChecked(o["editorMode"].toBool());
            m_editor->setEnabled(o["editorSupported"].toBool());
            m_args->setText(o["launchArgs"].toString());
            m_args->setEnabled(gdk);
            QStringList env;
            for (const auto& value : o["envVars"].toArray()) {
                env << value.toString();
            }
            m_env->setPlainText(env.join('\n'));
            m_env->setEnabled(gdk);
        },
        [this](const Error& error) {
            m_status->setVisible(true);
            m_status->setText(error.text());
        });
}

QStringList GameSettingsPage::changes() const
{
    QStringList args;
    if (m_ownData->isChecked() != m_loaded["isolated"].toBool()) {
        args << (m_ownData->isChecked() ? "--own-data" : "--shared-data");
    }
    if (m_console->isChecked() != m_loaded["console"].toBool()) {
        args << (m_console->isChecked() ? "--console" : "--no-console");
    }
    if (m_editor->isChecked() != m_loaded["editorMode"].toBool()) {
        args << (m_editor->isChecked() ? "--editor" : "--no-editor");
    }
    if (m_args->isEnabled() && m_args->text() != m_loaded["launchArgs"].toString()) {
        args << "--args=" + m_args->text();
    }
    QStringList before, now;
    for (const auto& value : m_loaded["envVars"].toArray()) {
        before << value.toString();
    }
    for (const auto& line : m_env->toPlainText().split('\n', Qt::SkipEmptyParts)) {
        if (!line.trimmed().isEmpty()) {
            now << line.trimmed();
        }
    }
    if (m_env->isEnabled() && before != now) {
        if (!before.isEmpty()) {
            args << "--clear-env";
        }
        for (const auto& line : now) {
            args << "--env=" + line;
        }
    }
    return args;
}

bool GameSettingsPage::apply()
{
    if (m_loaded.isEmpty()) {
        return true;
    }
    const auto args = changes();
    if (args.isEmpty()) {
        return true;
    }
    if (!runDialog(this, tr("Game Settings"), QStringList{ "instance", "set", m_instance->info().name } + args)) {
        return false;
    }
    load();
    APPLICATION->instances()->refresh();
    return true;
}

}  // namespace Levi
