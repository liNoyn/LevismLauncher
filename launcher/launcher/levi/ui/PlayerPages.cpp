// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/PlayerPages.h"
#include "ui_ScreenshotsPage.h"
#include "ui_ServersPage.h"

#include <QAbstractTableModel>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QRegularExpressionValidator>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QUrl>
#include <algorithm>
#include <utility>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "levi/Engine.h"
#include "levi/ui/InstancePages.h"
#include "minecraft/launch/MinecraftTarget.h"
#include "ui/GuiUtil.h"
#include "ui/dialogs/CustomMessageBox.h"

namespace Levi {

namespace {

constexpr int DefaultPort = 19132;

struct Server {
    QString index;  // its number in the game's file; empty for a new one
    QString name;
    QString address;  // host[:port], as typed
    QString added;
    QString online = "...";
    QString details;

    QString host() const
    {
        const auto colon = address.lastIndexOf(':');
        return (colon < 0 ? address : address.left(colon)).trimmed();
    }
    int port() const
    {
        const auto colon = address.lastIndexOf(':');
        return colon < 0 ? DefaultPort : address.mid(colon + 1).trimmed().toInt();
    }
    /// Whether the game's list can hold it.
    bool isValid() const { return !host().isEmpty() && !host().contains(':') && port() > 0 && port() < 65536; }

    QJsonObject toJson() const
    {
        const auto label = name.trimmed();
        QJsonObject o{ { "name", label.isEmpty() ? host() : label }, { "host", host() }, { "port", port() } };
        if (!index.isEmpty()) {
            o["index"] = index;
        }
        if (!added.isEmpty()) {
            o["added"] = added;
        }
        return o;
    }
};

QLabel* addMessage(QWidget* central)
{
    auto* label = new QLabel(central);
    label->setWordWrap(true);
    label->hide();
    static_cast<QBoxLayout*>(central->layout())->insertWidget(0, label);
    return label;
}

/// Asks for the player when the engine needs to know. Returns whether to try again.
bool resolvePlayer(QWidget* parent, BedrockInstance* instance, const Error& error)
{
    return (error.code == "ERR_PLAYER_REQUIRED" || error.code == "ERR_PLAYER_NOT_FOUND") && choosePlayer(parent, instance);
}

}  // namespace

// ------------------------------------------------------------ ServersModel

class ServersModel : public QAbstractTableModel {
    Q_OBJECT
   public:
    using QAbstractTableModel::QAbstractTableModel;

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(servers.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 3; }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
            return QAbstractTableModel::headerData(section, orientation, role);
        }
        return section == 0 ? tr("Name") : section == 1 ? tr("Address") : tr("Online");
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() >= servers.size()) {
            return {};
        }
        const auto& server = servers[index.row()];
        if (role == Qt::DecorationRole && index.column() == 0) {
            return QIcon::fromTheme("unknown_server");
        }
        if (role == Qt::ToolTipRole) {
            return server.details;
        }
        if (role == Qt::DisplayRole) {
            return index.column() == 0 ? plainName(server.name) : index.column() == 1 ? server.address : server.online;
        }
        return {};
    }

    void replace(QList<Server> list)
    {
        beginResetModel();
        servers = std::move(list);
        endResetModel();
    }
    void insert(int row, const Server& server)
    {
        beginInsertRows({}, row, row);
        servers.insert(row, server);
        endInsertRows();
    }
    void remove(int row)
    {
        beginRemoveRows({}, row, row);
        servers.removeAt(row);
        endRemoveRows();
    }
    void refresh(int row) { emit dataChanged(index(row, 0), index(row, 2)); }

    QList<Server> servers;
};

// ------------------------------------------------------------- ServersPage

ServersPage::ServersPage(BedrockInstance* instance, QWidget* parent)
    : QMainWindow(parent), m_instance(instance), m_ui(new Ui::ServersPage), m_model(new ServersModel(this))
{
    m_ui->setupUi(this);
    // Bedrock servers have no setting for resource packs
    m_ui->resourcesLabel->hide();
    m_ui->resourceComboBox->hide();
    m_message = addMessage(m_ui->centralwidget);

    // The game separates the fields of its list by colons
    m_ui->nameLine->setValidator(new QRegularExpressionValidator(QRegularExpression("[^:\\r\\n]*"), this));
    m_ui->addressLine->setValidator(new QRegularExpressionValidator(QRegularExpression("[^:\\s]*(:[0-9]{0,5})?"), this));

    auto* view = m_ui->serversView;
    view->setIconSize(QSize(64, 64));
    view->setModel(m_model);
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    view->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    view->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    view->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);

    auto* copyAddress = new QAction(tr("Copy Address"), this);
    connect(view, &QWidget::customContextMenuRequested, this, [this, view, copyAddress](const QPoint& pos) {
        auto* menu = m_ui->toolBar->createContextMenu(this, tr("Context menu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        copyAddress->setEnabled(currentRow() >= 0);
        menu->addAction(copyAddress);
        menu->popup(view->viewport()->mapToGlobal(pos));
    });
    connect(copyAddress, &QAction::triggered, this, [this] {
        if (const int row = currentRow(); row >= 0) {
            QApplication::clipboard()->setText(m_model->servers[row].address);
        }
    });
    connect(view, &QAbstractItemView::activated, this, [this] { join(); });
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateState(); });
    connect(m_ui->nameLine, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (const int row = currentRow(); row >= 0) {
            m_model->servers[row].name = text;
            m_model->refresh(row);
            changed();
        }
    });
    connect(m_ui->addressLine, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (const int row = currentRow(); row >= 0) {
            m_model->servers[row].address = text;
            m_model->servers[row].online = "...";
            m_model->refresh(row);
            changed();
        }
    });
    connect(m_ui->actionAdd, &QAction::triggered, this, &ServersPage::add);
    connect(m_ui->actionRemove, &QAction::triggered, this, &ServersPage::remove);
    connect(m_ui->actionMove_Up, &QAction::triggered, this, [this] { move(-1); });
    connect(m_ui->actionMove_Down, &QAction::triggered, this, [this] { move(1); });
    connect(m_ui->actionJoin, &QAction::triggered, this, &ServersPage::join);
    connect(m_ui->actionRefresh, &QAction::triggered, this, [this] {
        save(true);
        load();
    });
    connect(m_instance, &BaseInstance::runningStatusChanged, this, [this](bool running) {
        updateState();
        if (!running && isOpened) {
            load();  // the game may have changed the list
        }
    });
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(3000);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { save(false); });
    updateState();
}

ServersPage::~ServersPage()
{
    save(true);
    delete m_ui;
}

QIcon ServersPage::icon() const
{
    return QIcon::fromTheme("server", QIcon::fromTheme("unknown_server"));
}

void ServersPage::retranslate()
{
    m_ui->retranslateUi(this);
}

void ServersPage::openedImpl()
{
    load();
}

void ServersPage::closedImpl()
{
    save(true);
}

void ServersPage::showError(const QString& text)
{
    m_message->setText(text);
    m_message->setVisible(!text.isEmpty());
}

void ServersPage::load()
{
    if (m_dirty) {
        return;
    }
    request(
        this, addFlags({ "server", "list", "--no-ping" }, scopeOf(m_instance)),
        [this](const QJsonDocument& doc) {
            if (m_dirty) {
                return;  // edited meanwhile
            }
            showError({});
            const int row = currentRow();
            QList<Server> list;
            for (const auto& value : doc.array()) {
                const auto o = value.toObject();
                const int port = o["port"].toInt();
                const auto host = o["host"].toString();
                Server server{ .index = o["index"].toString(),
                               .name = o["name"].toString(),
                               .address = port == DefaultPort ? host : QString("%1:%2").arg(host).arg(port),
                               .added = o["added"].toString() };
                list << server;
            }
            m_model->replace(std::move(list));
            m_loaded = true;
            select(row);
            updateState();
            ping();
        },
        [this](const Error& error) {
            if (isOpened && resolvePlayer(this, m_instance, error)) {
                load();
                return;
            }
            m_loaded = false;
            m_model->replace({});
            showError(error.text().section('\n', 0, 0));
            updateState();
        });
}

void ServersPage::ping()
{
    const int round = ++m_pingRound;
    request(this, addFlags({ "server", "list" }, scopeOf(m_instance)), [this, round](const QJsonDocument& doc) {
        if (round != m_pingRound) {
            return;
        }
        for (const auto& value : doc.array()) {
            const auto o = value.toObject();
            for (int row = 0; row < m_model->servers.size(); ++row) {
                auto& server = m_model->servers[row];
                if (server.host() != o["host"].toString() || server.port() != o["port"].toInt()) {
                    continue;
                }
                const bool online = o["status"].toString() == "online";
                server.online = online ? QString("%1 / %2").arg(o["players"].toInt()).arg(o["maxPlayers"].toInt()) : tr("Offline");
                server.details =
                    online ? QString("%1\nMinecraft %2\n%3 ms").arg(o["motd"].toString(), o["version"].toString()).arg(o["latencyMs"].toInteger())
                           : QString();
                m_model->refresh(row);
            }
        }
    });
}

void ServersPage::changed()
{
    m_dirty = true;
    m_saveTimer.start();
}

void ServersPage::save(bool wait)
{
    m_saveTimer.stop();
    if (!m_dirty || !m_loaded) {
        return;
    }
    QJsonArray list;
    for (const auto& server : std::as_const(m_model->servers)) {
        // One without an address is still being typed; it stays only here.
        if (server.isValid()) {
            list << server.toJson();
        }
    }
    const bool complete = list.size() == m_model->servers.size();
    auto args =
        addFlags({ "server", "save", "--", QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)) }, scopeOf(m_instance));
    m_dirty = false;
    if (m_saveWhileRunning) {
        args = addFlags(args, { "--yes" });
    }
    if (wait) {
        Error error;
        bool saved = requestSync(args, nullptr, &error);
        if (!saved && error.code == "ERR_CONFIRMATION_REQUIRED") {
            if (!askWhileRunning(error)) {
                return;
            }
            saved = requestSync(addFlags(args, { "--yes" }), nullptr, &error);
        }
        if (!saved) {
            qWarning() << "Could not save the server list:" << error.message;
            CustomMessageBox::selectable(nullptr, tr("Error"), tr("The server list could not be saved.") + "\n\n" + error.text(),
                                         QMessageBox::Warning)
                ->exec();
        }
        return;
    }
    request(
        this, args,
        [this, complete](const QJsonDocument&) {
            showError({});
            if (complete) {
                load();  // for the numbers of new servers
            }
        },
        [this](const Error& error) {
            if (error.code == "ERR_CONFIRMATION_REQUIRED") {
                if (askWhileRunning(error)) {
                    m_dirty = true;
                    save(false);
                } else {
                    load();
                }
                return;
            }
            showError(tr("The server list could not be saved.") + ' ' + error.text());
        });
}

bool ServersPage::askWhileRunning(const Error& error)
{
    auto question = error.message;
    question.remove("confirmation required: ");
    m_saveWhileRunning = CustomMessageBox::selectable(isVisible() ? this : nullptr, tr("Servers"), explain(question), QMessageBox::Question,
                                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                             ->exec() == QMessageBox::Yes;
    return m_saveWhileRunning;
}

int ServersPage::currentRow() const
{
    const auto rows = m_ui->serversView->selectionModel()->selectedRows();
    return rows.size() == 1 ? rows.first().row() : -1;
}

void ServersPage::select(int row)
{
    if (row >= 0 && row < m_model->rowCount()) {
        m_ui->serversView->selectionModel()->setCurrentIndex(m_model->index(row, 0),
                                                             QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
}

void ServersPage::updateState()
{
    const int row = currentRow();
    const bool editable = m_loaded && !m_instance->isRunning();
    const bool one = editable && row >= 0;
    m_ui->nameLine->setEnabled(one);
    m_ui->addressLine->setEnabled(one);
    m_ui->actionMove_Up->setEnabled(one && row > 0);
    m_ui->actionMove_Down->setEnabled(one && row + 1 < m_model->rowCount());
    m_ui->actionJoin->setEnabled(one);
    m_ui->actionRemove->setEnabled(editable && m_ui->serversView->selectionModel()->hasSelection());
    m_ui->actionAdd->setEnabled(editable);
    const auto server = row >= 0 ? m_model->servers[row] : Server{};
    // Setting the same text would move the cursor of someone typing
    if (m_ui->nameLine->text() != server.name) {
        m_ui->nameLine->setText(server.name);
    }
    if (m_ui->addressLine->text() != server.address) {
        m_ui->addressLine->setText(server.address);
    }
}

void ServersPage::add()
{
    const int row = currentRow() >= 0 ? currentRow() + 1 : m_model->rowCount();
    m_model->insert(row, Server{ .name = tr("Minecraft Server") });
    select(row);
    m_ui->nameLine->setFocus();
    m_ui->nameLine->selectAll();
    changed();
}

void ServersPage::remove()
{
    QList<int> rows;
    for (const auto& index : m_ui->serversView->selectionModel()->selectedRows()) {
        rows << index.row();
    }
    if (rows.isEmpty()) {
        return;
    }
    std::sort(rows.begin(), rows.end(), std::greater<>());
    const auto text = rows.size() == 1
                          ? tr("You are about to remove \"%1\".\n"
                               "This is permanent and the server will be gone from your list forever (A LONG TIME).\n\n"
                               "Are you sure?")
                                .arg(m_model->servers[rows.first()].name)
                          : tr("You are about to remove the %n selected servers.\n"
                               "This is permanent and the servers will be gone from your list forever (A LONG TIME).\n\n"
                               "Are you sure?",
                               "", static_cast<int>(rows.size()));
    if (CustomMessageBox::selectable(this, tr("Confirm Removal"), text, QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No,
                                     QMessageBox::No)
            ->exec() != QMessageBox::Yes) {
        return;
    }
    for (const int row : rows) {
        m_model->remove(row);
    }
    updateState();
    changed();
}

void ServersPage::move(int by)
{
    const int row = currentRow();
    if (row < 0 || row + by < 0 || row + by >= m_model->rowCount()) {
        return;
    }
    m_model->servers.swapItemsAt(row, row + by);
    m_model->refresh(row);
    m_model->refresh(row + by);
    select(row + by);
    changed();
}

void ServersPage::join()
{
    const int row = currentRow();
    if (row < 0 || !m_ui->actionJoin->isEnabled() || !m_model->servers[row].isValid()) {
        return;
    }
    save(true);
    auto target = std::make_shared<MinecraftTarget>();
    target->address = m_model->servers[row].host();
    target->port = static_cast<quint16>(m_model->servers[row].port());
    APPLICATION->launch(m_instance, LaunchMode::Normal, target);
}

// --------------------------------------------------------- ScreenshotsPage

namespace {

enum ScreenshotRoles { PathRole = Qt::UserRole + 1, LabelRole };

/// Edits the name in the middle, below the picture.
class NameDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        auto* editor = QStyledItemDelegate::createEditor(parent, option, index);
        if (auto* line = qobject_cast<QLineEdit*>(editor)) {
            line->setAlignment(Qt::AlignHCenter);
            line->setFrame(true);
            line->setMaximumWidth(192);
        }
        return editor;
    }
};

/// The picture and the files of the same name that belong to it.
QFileInfoList filesOf(const QString& picture)
{
    const QFileInfo info(picture);
    QFileInfoList out;
    for (const auto& file : info.dir().entryInfoList(QDir::Files | QDir::Hidden)) {
        if (file.completeBaseName().compare(info.completeBaseName(), Qt::CaseInsensitive) == 0) {
            out << file;
        }
    }
    return out;
}

}  // namespace

ScreenshotsPage::ScreenshotsPage(BedrockInstance* instance, QWidget* parent)
    : QMainWindow(parent), m_instance(instance), m_ui(new Ui::ScreenshotsPage), m_model(new QStandardItemModel(this))
{
    m_ui->setupUi(this);
    m_message = addMessage(m_ui->centralwidget);
    // Uploading needs a key for Imgur, which this launcher does not have
    m_ui->toolBar->reset();
    for (auto* action : { m_ui->actionCopy_Image, m_ui->actionCopy_File_s, m_ui->actionDelete, m_ui->actionRename, m_ui->actionView_Folder }) {
        m_ui->toolBar->addAction(action);
    }
    m_ui->toolBar->insertSpacer(m_ui->actionView_Folder);

    auto* view = m_ui->listView;
    view->setIconSize(QSize(128, 128));
    view->setGridSize(QSize(192, 160));
    view->setSpacing(9);
    view->setViewMode(QListView::IconMode);
    view->setResizeMode(QListView::Adjust);
    view->setMovement(QListView::Static);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setItemDelegate(new NameDelegate(this));
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    view->setModel(m_model);
    view->installEventFilter(this);
    connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint& pos) {
        auto* menu = m_ui->toolBar->createContextMenu(this, tr("Context menu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(view->viewport()->mapToGlobal(pos));
    });
    connect(view, &QAbstractItemView::activated, this,
            [](const QModelIndex& index) { DesktopServices::openPath(QFileInfo(index.data(PathRole).toString())); });
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateState(); });
    connect(m_model, &QStandardItemModel::itemChanged, this, &ScreenshotsPage::renamed);
    connect(m_ui->actionCopy_Image, &QAction::triggered, this, &ScreenshotsPage::copyImage);
    connect(m_ui->actionCopy_File_s, &QAction::triggered, this, &ScreenshotsPage::copyFiles);
    connect(m_ui->actionDelete, &QAction::triggered, this, &ScreenshotsPage::remove);
    connect(m_ui->actionRename, &QAction::triggered, this, &ScreenshotsPage::rename);
    connect(m_ui->actionView_Folder, &QAction::triggered, this, [this] {
        runDialog(this, tr("View Folder"),
                  addFlags({ "instance", "path", "--open", "--", m_instance->info().name, "screenshots" }, scopeOf(m_instance).mid(2)));
    });
    // One picture at a time between events, so that the window stays responsive
    connect(&m_thumbnails, &QTimer::timeout, this, &ScreenshotsPage::loadNextThumbnail);
    updateState();
}

ScreenshotsPage::~ScreenshotsPage()
{
    delete m_ui;
}

void ScreenshotsPage::retranslate()
{
    m_ui->retranslateUi(this);
}

void ScreenshotsPage::openedImpl()
{
    load();
}

void ScreenshotsPage::load()
{
    request(
        this, addFlags({ "screenshot", "list" }, scopeOf(m_instance)),
        [this](const QJsonDocument& doc) {
            m_message->hide();
            show(doc);
        },
        [this](const Error& error) {
            if (isOpened && resolvePlayer(this, m_instance, error)) {
                load();
                return;
            }
            show({});
            m_message->setText(error.text().section('\n', 0, 0));
            m_message->show();
        });
}

void ScreenshotsPage::show(const QJsonDocument& doc)
{
    static const QRegularExpression s_generated("^[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}$");
    m_filling = true;
    m_model->clear();
    for (const auto& value : doc.array()) {
        const auto o = value.toObject();
        const auto path = o["path"].toString();
        auto label = QFileInfo(path).completeBaseName();
        const auto taken = QDateTime::fromString(o["takenAt"].toString(), Qt::ISODateWithMs);
        if (s_generated.match(label).hasMatch() && taken.isValid()) {
            label = taken.toLocalTime().toString("yyyy-MM-dd_HH.mm.ss");  // as Java Edition names them
        }
        auto* item = new QStandardItem(QIcon::fromTheme("screenshot-placeholder"), label);
        item->setData(path, PathRole);
        item->setData(label, LabelRole);
        item->setToolTip(QDir::toNativeSeparators(path));
        m_model->appendRow(item);
    }
    m_filling = false;
    m_nextThumbnail = 0;
    m_thumbnails.start(0);
    updateState();
}

void ScreenshotsPage::loadNextThumbnail()
{
    auto* item = m_model->item(m_nextThumbnail++);
    if (item == nullptr) {
        m_thumbnails.stop();
        return;
    }
    QImageReader reader(item->data(PathRole).toString());
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    if (const auto size = reader.size(); size.isValid()) {
        reader.setScaledSize(size.scaled(256, 256, Qt::KeepAspectRatio));
    }
    const auto image = reader.read();
    if (image.isNull()) {
        return;
    }
    // A square, so that all names are at the same height
    QPixmap square(256, 256);
    square.fill(Qt::transparent);
    QPainter painter(&square);
    painter.drawImage((256 - image.width()) / 2, (256 - image.height()) / 2, image);
    painter.end();
    m_filling = true;
    item->setIcon(square);
    m_filling = false;
}

void ScreenshotsPage::updateState()
{
    const auto count = selectedPaths().size();
    m_ui->actionCopy_Image->setEnabled(count == 1);
    m_ui->actionCopy_File_s->setEnabled(count > 0);
    m_ui->actionDelete->setEnabled(count > 0);
    m_ui->actionRename->setEnabled(count == 1);
}

QStringList ScreenshotsPage::selectedPaths() const
{
    QStringList out;
    for (const auto& index : m_ui->listView->selectionModel()->selectedIndexes()) {
        out << index.data(PathRole).toString();
    }
    return out;
}

void ScreenshotsPage::copyImage()
{
    const QImage image(selectedPaths().value(0));
    if (!image.isNull()) {
        QApplication::clipboard()->setImage(image);
    }
}

void ScreenshotsPage::copyFiles()
{
    QList<QUrl> urls;
    for (const auto& path : selectedPaths()) {
        urls << QUrl::fromLocalFile(path);
    }
    if (!urls.isEmpty()) {
        auto* data = new QMimeData;
        data->setUrls(urls);
        QApplication::clipboard()->setMimeData(data);
    }
}

void ScreenshotsPage::remove()
{
    const auto paths = selectedPaths();
    if (paths.isEmpty()) {
        return;
    }
    const auto text = paths.size() > 1
                          ? tr("You are about to delete %n screenshots.\n"
                               "These screenshots will be sent to your %1.\n\n"
                               "Are you sure?",
                               "", static_cast<int>(paths.size()))
                                .arg(GuiUtil::trashName())
                          : tr("You are about to delete the selected screenshot.\n"
                               "This screenshot will be sent to your %1.\n\n"
                               "Are you sure?")
                                .arg(GuiUtil::trashName());
    if (CustomMessageBox::selectable(this, tr("Confirm Deletion"), text, QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No)->exec() !=
        QMessageBox::Yes) {
        return;
    }
    QStringList failed;
    for (const auto& path : paths) {
        for (const auto& file : filesOf(path)) {
            if (!FS::trash(file.absoluteFilePath())) {
                failed << file.absoluteFilePath();
            }
        }
    }
    if (!failed.isEmpty()) {
        CustomMessageBox::selectable(this, tr("Error"), tr("Could not move %1 to the recycle bin.").arg(failed.join('\n')),
                                     QMessageBox::Critical)
            ->exec();
    }
    load();
}

void ScreenshotsPage::rename()
{
    if (const auto selected = m_ui->listView->selectionModel()->selectedIndexes(); selected.size() == 1) {
        m_ui->listView->edit(selected.first());
    }
}

void ScreenshotsPage::renamed(QStandardItem* item)
{
    const auto before = item->data(LabelRole).toString();
    const auto name = item->text().trimmed();
    if (m_filling || name == before) {
        return;
    }
    const auto path = item->data(PathRole).toString();
    const auto files = filesOf(path);
    QString problem;
    if (name.isEmpty() || name != FS::RemoveInvalidFilenameChars(name, '-') || name.endsWith('.')) {
        problem = tr("\"%1\" cannot be the name of a file.").arg(name);
    }
    for (const auto& file : files) {
        const auto target = file.dir().filePath(name + '.' + file.suffix());
        if (problem.isEmpty() && QFileInfo::exists(target)) {
            problem = tr("%1 already exists.").arg(QDir::toNativeSeparators(target));
        }
    }
    if (problem.isEmpty()) {
        QList<std::pair<QString, QString>> done;
        for (const auto& file : files) {
            const auto target = file.dir().filePath(name + '.' + file.suffix());
            if (!QFile::rename(file.absoluteFilePath(), target)) {
                problem = tr("%1 could not be renamed.").arg(QDir::toNativeSeparators(file.absoluteFilePath()));
                for (const auto& [from, to] : std::as_const(done)) {
                    QFile::rename(to, from);
                }
                break;
            }
            done << std::pair(file.absoluteFilePath(), target);
        }
    }
    m_filling = true;
    if (problem.isEmpty()) {
        const QFileInfo info(path);
        item->setData(info.dir().filePath(name + '.' + info.suffix()), PathRole);
        item->setData(name, LabelRole);
        item->setText(name);
    } else {
        item->setText(before);
    }
    m_filling = false;
    if (!problem.isEmpty()) {
        CustomMessageBox::selectable(this, tr("Error"), problem, QMessageBox::Critical)->exec();
    }
}

bool ScreenshotsPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_ui->listView && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->matches(QKeySequence::Copy)) {
            copyFiles();
            return true;
        }
        if (key->key() == Qt::Key_Delete) {
            remove();
            return true;
        }
        if (key->key() == Qt::Key_F2) {
            rename();
            return true;
        }
        if (key->key() == Qt::Key_F5) {
            load();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

}  // namespace Levi

#include "PlayerPages.moc"
