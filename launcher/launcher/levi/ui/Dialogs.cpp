// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/Dialogs.h"

#include <QCheckBox>
#include <QDir>
#include <QRegularExpression>
#include <QLocale>
#include <QFormLayout>
#include <QFileDialog>
#include <QPushButton>
#include <QTreeWidget>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QVBoxLayout>

#include "Application.h"
#include "InstanceList.h"
#include "levi/BedrockInstance.h"
#include "levi/Engine.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "levi/ui/InstancePages.h"
#include "FileSystem.h"
#include "meta/VersionList.h"
#include "ui/dialogs/VersionSelectDialog.h"

namespace Levi {

QString chooseInstance(QWidget* parent, const QString& title, BedrockInstance* except)
{
    QStringList names;
    auto* instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); ++i) {
        if (instances->at(i) != except) {
            names << instances->at(i)->id();
        }
    }
    if (names.isEmpty()) {
        return {};
    }
    bool ok = false;
    const auto name = QInputDialog::getItem(parent, title, QObject::tr("Instance:"), names, 0, false, &ok);
    return ok ? name : QString();
}

QString chooseLoaderVersion(QWidget* parent, const QString& instance)
{
    EngineVersionList list(EngineVersionList::Kind::Loader, { "loader", "versions", "-i", instance, "--prerelease" });
    VersionSelectDialog dialog(&list, QObject::tr("Select LeviLamina version"), parent, false);
    dialog.setEmptyString(QObject::tr("No LeviLamina version supports this game version."));
    dialog.setResizeOn(0);
    if (dialog.exec() != QDialog::Accepted || !dialog.selectedVersion()) {
        return {};
    }
    return dialog.selectedVersion()->name();
}

QStringList CreateInstanceTask::command() const
{
    QStringList out = addFlags(m_args, { "--name=" + modifiedName() });
    if (m_canCopyData && shouldCopyTemplateDir()) {
        out = addFlags(out, { "--copy-data-from=system" });
    }
    return out;
}

// ------------------------------------------------------- EngineVersionList

EngineVersionList::EngineVersionList(Kind kind, QStringList args, QObject* parent)
    : BaseVersionList(parent), m_kind(kind), m_args(std::move(args))
{}

BaseVersionList::RoleList EngineVersionList::providesRoles() const
{
    if (m_kind == Kind::Game) {
        return { VersionPointerRole, VersionRole, VersionIdRole, TypeRole, Meta::VersionList::TimeRole, LeviLaminaRole };
    }
    return { VersionPointerRole, VersionRole, VersionIdRole, TypeRole };
}

QVariant EngineVersionList::data(const QModelIndex& index, int role) const
{
    if (m_kind == Kind::Game && index.isValid() && index.row() < count()) {
        const auto& version = std::static_pointer_cast<EngineVersion>(m_versions[index.row()])->data;
        if (role == Meta::VersionList::TimeRole) {
            return QDateTime::fromString(version["released"].toString(), Qt::ISODate).toLocalTime();
        }
        if (role == LeviLaminaRole) {
            // Newest first; a pre-release only when there is nothing else
            const auto loaders = version["loaderVersions"].toArray();
            for (const auto& loader : loaders) {
                if (!loader.toString().contains('-')) {
                    return loader.toString();
                }
            }
            return loaders.isEmpty() ? QString() : loaders.first().toString();
        }
    }
    // The view sorts descending by this; keep the engine's order.
    return role == SortRole ? QVariant(count() - index.row()) : BaseVersionList::data(index, role);
}

BaseVersion::Ptr EngineVersionList::getRecommended() const
{
    for (const auto& version : m_versions) {
        if (!std::static_pointer_cast<EngineVersion>(version)->data["prerelease"].toBool()) {
            return version;
        }
    }
    return m_versions.value(0);
}

namespace {
/// A game version without a LeviLamina is an empty list, not an error.
class ListTask : public EngineTask {
   public:
    using EngineTask::EngineTask;

   protected:
    void emitFailed(QString reason) override
    {
        if (error().code == "ERR_LL_NOT_SUPPORTED") {
            emitSucceeded();
        } else {
            EngineTask::emitFailed(std::move(reason));
        }
    }
};
}  // namespace

Task::Ptr EngineVersionList::getLoadTask(bool)
{
    auto task = makeShared<ListTask>(m_args);
    auto* raw = task.get();
    connect(raw, &Task::succeeded, this, [this, raw] {
        QList<BaseVersion::Ptr> versions;
        for (const auto& value : raw->result().array()) {
            const auto object = value.toObject();
            QString type;
            if (m_kind == Kind::Game) {
                const auto channel = object["channel"].toString();
                type = QString("%1 (%2)").arg(channel.left(1).toUpper() + channel.mid(1), object["type"].toString().toUpper());
            } else {
                type = object["prerelease"].toBool() ? tr("Pre-release") : tr("Release");
                if (object["installed"].toBool()) {
                    type = tr("%1 (installed)").arg(type);
                }
            }
            versions << std::make_shared<EngineVersion>(object["version"].toString(), type, object);
        }
        updateListData(versions);
    });
    return task;
}

void EngineVersionList::updateListData(QList<BaseVersion::Ptr> versions)
{
    beginResetModel();
    m_versions = std::move(versions);
    m_loaded = true;
    endResetModel();
}

// ----------------------------------------------------- WorldSettingsDialog

namespace {
enum FieldRoles { KeyRole = Qt::UserRole + 1, TypeRole, OldRole };

QString valueText(const QJsonValue& value)
{
    if (value.isString()) {
        return value.toString();
    }
    if (value.isDouble()) {
        const auto number = value.toDouble();
        const auto integer = value.toInteger();
        return static_cast<double>(integer) == number ? QString::number(integer) : QString::number(number, 'g', 9);
    }
    if (value.isBool()) {
        return value.toBool() ? "1" : "0";
    }
    return QString::fromUtf8(value.isArray() ? QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)
                                             : QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
}
}  // namespace

WorldSettingsDialog::WorldSettingsDialog(QStringList scope, QString world, const QString& name, QWidget* parent)
    : QDialog(parent), m_scope(std::move(scope)), m_world(std::move(world))
{
    setWindowTitle(tr("World Settings: %1").arg(name));
    resize(620, 600);
    auto* layout = new QVBoxLayout(this);
    auto* search = new QLineEdit(this);
    search->setPlaceholderText(tr("Search"));
    search->setClearButtonEnabled(true);
    layout->addWidget(search);

    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels({ tr("Setting"), tr("Type"), tr("Value") });
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    layout->addWidget(m_table);

    m_status = new QLabel(tr("Loading..."), this);
    layout->addWidget(m_status);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(buttons, &QDialogButtonBox::accepted, this, &WorldSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        for (int row = 0; row < m_table->rowCount(); ++row) {
            m_table->setRowHidden(row, !m_table->item(row, 0)->text().contains(text, Qt::CaseInsensitive));
        }
    });

    request(
        this, addFlags({ "world", "get", "--", m_world }, m_scope),
        [this](const QJsonDocument& doc) {
            addFields(doc.object()["fields"].toArray(), {});
            m_status->setText(tr("0 is off and 1 is on. Values of a wrong type are refused."));
        },
        [this](const Error& error) { m_status->setText(error.text()); });
}

void WorldSettingsDialog::addFields(const QJsonArray& fields, const QString& prefix)
{
    for (const auto& entry : fields) {
        const auto field = entry.toObject();
        const auto key = prefix + field["name"].toString();
        const auto type = field["type"].toString();
        const auto text = valueText(field["value"]);
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        auto* name = new QTableWidgetItem(key);
        name->setFlags(name->flags() & ~Qt::ItemIsEditable);
        auto* kind = new QTableWidgetItem(type);
        kind->setFlags(kind->flags() & ~Qt::ItemIsEditable);
        auto* value = new QTableWidgetItem(text);
        value->setData(KeyRole, key);
        value->setData(OldRole, text);
        if (const auto label = field["label"].toString(); !label.isEmpty()) {
            value->setToolTip(label);
        }
        if (type == "compound" || type == "list") {
            value->setFlags(value->flags() & ~Qt::ItemIsEditable);
        }
        m_table->setItem(row, 0, name);
        m_table->setItem(row, 1, kind);
        m_table->setItem(row, 2, value);
    }
}

void WorldSettingsDialog::accept()
{
    m_table->setCurrentItem(nullptr);  // commits an open editor
    QStringList changes;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const auto* item = m_table->item(row, 2);
        if (item->text() != item->data(OldRole).toString()) {
            changes << item->data(KeyRole).toString() + '=' + item->text();
        }
    }
    if (changes.isEmpty() ||
        runDialog(this, windowTitle(), addFlags(QStringList{ "world", "set", "--", m_world } + changes, m_scope))) {
        QDialog::accept();
    }
}

// ------------------------------------------------------- WorldPacksDialog

namespace {
enum PackRoles { PathRole = Qt::UserRole + 1, WasOnRole };
}  // namespace

WorldPacksDialog::WorldPacksDialog(QStringList scope, QString world, const QString& name, QWidget* parent)
    : QDialog(parent), m_scope(std::move(scope)), m_world(std::move(world))
{
    setWindowTitle(tr("Packs of %1").arg(name));
    resize(620, 520);
    auto* layout = new QVBoxLayout(this);
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderLabels({ tr("Name"), tr("Version") });
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setIconSize({ 32, 32 });
    m_tree->setAlternatingRowColors(true);
    layout->addWidget(m_tree);
    m_status = new QLabel(tr("Loading..."), this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(buttons, &QDialogButtonBox::accepted, this, &WorldPacksDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    request(
        this, addFlags({ "pack", "list", "--kind=resource", "--kind=behavior", "--world=" + m_world }, m_scope),
        [this](const QJsonDocument& doc) {
            QHash<QString, QTreeWidgetItem*> groups;
            for (const auto& [kind, title] : { std::pair(QString("behavior"), tr("Behavior Packs")), std::pair(QString("resource"), tr("Resource Packs")) }) {
                auto* group = new QTreeWidgetItem(m_tree, { title });
                group->setFlags(Qt::ItemIsEnabled);
                group->setFirstColumnSpanned(true);
                group->setExpanded(true);
                groups[kind] = group;
            }
            for (const auto& value : doc.array()) {
                const auto pack = value.toObject();
                auto* group = groups.value(pack["kind"].toString());
                if (group == nullptr || !pack.contains("enabled")) {
                    continue;
                }
                auto* item = new QTreeWidgetItem(group, { pack["name"].toString(), pack["version"].toString() });
                const QPixmap icon(pack["icon"].toString());
                item->setIcon(0, icon.isNull() ? QIcon::fromTheme("resourcepacks") : QIcon(icon));
                item->setToolTip(0, pack["description"].toString());
                item->setCheckState(0, pack["enabled"].toBool() ? Qt::Checked : Qt::Unchecked);
                item->setData(0, PathRole, pack["path"].toString());
                item->setData(0, WasOnRole, pack["enabled"].toBool());
            }
            m_status->setText(tr("Some behavior packs also need experiments to be turned on in the settings of the world."));
        },
        [this](const Error& error) { m_status->setText(error.text()); });
}

void WorldPacksDialog::accept()
{
    QStringList on, off;
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g) {
        const auto* group = m_tree->topLevelItem(g);
        for (int i = 0; i < group->childCount(); ++i) {
            const auto* item = group->child(i);
            const bool checked = item->checkState(0) == Qt::Checked;
            if (checked != item->data(0, WasOnRole).toBool()) {
                (checked ? on : off) << item->data(0, PathRole).toString();
            }
        }
    }
    for (const auto& [command, packs] : { std::pair(QString("disable"), off), std::pair(QString("enable"), on) }) {
        if (!packs.isEmpty() &&
            !runDialog(this, windowTitle(), addFlags(QStringList{ "pack", command, "--world=" + m_world, "--" } + packs, m_scope))) {
            return;
        }
    }
    QDialog::accept();
}

// ----------------------------------------------------- ExportModpackDialog

namespace {
enum ExportRoles { ExportIdRole = Qt::UserRole + 1, ExportSizeRole, ExportOwnerRole, ExportRequiredRole };
}  // namespace

ExportModpackDialog::ExportModpackDialog(BedrockInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(tr("Export Modpack"));
    resize(680, 620);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    m_name = new QLineEdit(instance->name(), this);
    m_version = new QLineEdit("1.0.0", this);
    form->addRow(tr("Name:"), m_name);
    form->addRow(tr("Version:"), m_version);
    layout->addLayout(form);

    m_tree = new QTreeWidget(this);
    m_tree->setHeaderLabels({ tr("Name"), tr("Version"), tr("Size") });
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->setAlternatingRowColors(true);
    layout->addWidget(m_tree, 1);
    m_status = new QLabel(tr("Loading..."), this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    auto* note = new QLabel(tr("Settings that seem to be about your servers and worlds, or that have a folder of this PC in them, are not "
                               "ticked. Look at the others, too, before you share the file. "
                               "Mods from the catalogue are not in the file; they are downloaded when it is imported."),
                            this);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Export"));
    m_ok->setEnabled(false);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(buttons, &QDialogButtonBox::accepted, this, &ExportModpackDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    connect(m_tree, &QTreeWidget::itemChanged, this, [this] {
        if (!m_filling) {
            updateState();
        }
    });
    connect(m_name, &QLineEdit::textChanged, this, [this] { updateState(); });
    connect(m_version, &QLineEdit::textChanged, this, [this] { updateState(); });

    request(
        this, addFlags({ "instance", "export", "--dry-run", "--", instance->id() }, scopeOf(instance).mid(2)),
        [this](const QJsonDocument& doc) { fill(doc.object()["items"].toArray()); },
        [this](const Error& error) { m_status->setText(error.text()); });
}

void ExportModpackDialog::fill(const QJsonArray& items)
{
    m_filling = true;
    const QList<std::pair<QStringList, QString>> kinds{
        { { "dependency" }, tr("Mods from the catalogue") },
        { { "mod", "localPackage" }, tr("Mods added from files") },
        { { "config" }, tr("Settings of mods") },
        { { "world" }, tr("Worlds") },
        { { "resourcePack" }, tr("Resource Packs") },
        { { "behaviorPack", "addon" }, tr("Behavior Packs") },
        { { "skinPack" }, tr("Skin Packs") },
    };
    for (const auto& [names, title] : kinds) {
        QTreeWidgetItem* group = nullptr;
        for (const auto& value : items) {
            const auto item = value.toObject();
            if (!names.contains(item["kind"].toString())) {
                continue;
            }
            if (group == nullptr) {
                group = new QTreeWidgetItem(m_tree, { title });
                group->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
            }
            const bool required = item["required"].toBool();
            const bool off = item["off"].toBool();
            auto name = plainName(item["title"].toString(item["name"].toString()));
            if (off) {
                name = tr("%1 (turned off)").arg(name);
            }
            const auto size = item["size"].toInteger();
            auto* row = new QTreeWidgetItem(group, { name, item["kind"] == "world" ? QString() : item["detail"].toString(),
                                                     size > 0 ? QLocale().formattedDataSize(size) : QString() });
            row->setToolTip(0, item["name"].toString());
            row->setData(0, ExportIdRole, item["id"].toString());
            row->setData(0, ExportSizeRole, size);
            row->setData(0, ExportOwnerRole, item["owner"].toString());
            row->setData(0, ExportRequiredRole, required);
            row->setCheckState(0, off ? Qt::Unchecked : Qt::Checked);
            if (required) {
                row->setFlags(row->flags() & ~Qt::ItemIsUserCheckable);
                row->setToolTip(0, tr("The modpack needs this."));
            } else if (off) {
                row->setToolTip(0, tr("This mod is turned off here. Importing the modpack turns it on."));
            }
            const auto files = item["configs"].toArray();
            if (!files.isEmpty()) {
                row->setFlags(row->flags() | Qt::ItemIsAutoTristate);
            }
            for (const auto& entry : files) {
                const auto config = entry.toObject();
                const auto bytes = config["size"].toInteger();
                const auto reason = config["private"].toString();
                auto* file = new QTreeWidgetItem(row, { config["path"].toString(), QString(), QLocale().formattedDataSize(bytes) });
                file->setData(0, ExportIdRole, config["id"].toString());
                file->setData(0, ExportSizeRole, bytes);
                file->setCheckState(0, reason.isEmpty() ? Qt::Checked : Qt::Unchecked);
                if (!reason.isEmpty()) {
                    file->setToolTip(0, reason == "path" ? tr("A folder of this PC is in this file.")
                                                         : tr("This file seems to be about your servers, worlds or accounts."));
                }
            }
        }
    }
    m_tree->expandToDepth(0);
    // Show what is not ticked
    for (QTreeWidgetItemIterator it(m_tree); *it != nullptr; ++it) {
        if ((*it)->childCount() > 0 && (*it)->checkState(0) != Qt::Checked) {
            (*it)->setExpanded(true);
        }
    }
    m_filling = false;
    updateState();
}

void ExportModpackDialog::updateState()
{
    m_filling = true;
    QHash<QString, bool> chosen;
    QList<QTreeWidgetItem*> rows;
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g) {
        for (int i = 0; i < m_tree->topLevelItem(g)->childCount(); ++i) {
            auto* row = m_tree->topLevelItem(g)->child(i);
            if (row->data(0, ExportRequiredRole).toBool()) {
                row->setCheckState(0, Qt::Checked);  // the box of the group changes it too
            }
            rows << row;
            chosen[row->data(0, ExportIdRole).toString()] = row->checkState(0) != Qt::Unchecked;
        }
    }
    int count = 0;
    qint64 size = 0;
    for (auto* row : std::as_const(rows)) {
        // Settings go with their mod
        const bool withOwner = chosen.value(row->data(0, ExportOwnerRole).toString(), true);
        row->setDisabled(!withOwner);
        if (!withOwner || row->checkState(0) == Qt::Unchecked) {
            continue;
        }
        ++count;
        if (row->childCount() == 0) {
            size += row->data(0, ExportSizeRole).toLongLong();
        }
        for (int i = 0; i < row->childCount(); ++i) {
            if (row->child(i)->checkState(0) == Qt::Checked) {
                size += row->child(i)->data(0, ExportSizeRole).toLongLong();
            }
        }
    }
    m_filling = false;
    if (!rows.isEmpty()) {
        m_status->setText(tr("%1 of %2 chosen, %3 before compression")
                              .arg(count)
                              .arg(rows.size())
                              .arg(QLocale().formattedDataSize(size)));
    }
    static const QRegularExpression s_version("^\\d+\\.\\d+\\.\\d+([-+][0-9A-Za-z.+-]+)?$");
    m_ok->setEnabled(!rows.isEmpty() && !m_name->text().trimmed().isEmpty() && s_version.match(m_version->text().trimmed()).hasMatch());
}

void ExportModpackDialog::accept()
{
    auto fileName = m_name->text().trimmed() + '-' + m_version->text().trimmed();
    fileName = FS::RemoveInvalidFilenameChars(fileName, '_');
    const auto file = QFileDialog::getSaveFileName(this, tr("Export Modpack"), QDir::home().filePath(fileName + ".mcmodpack"),
                                                   tr("LeviMC modpack") + " (*.mcmodpack)");
    if (file.isEmpty()) {
        return;
    }
    QStringList args{ "instance", "export", "--output=" + file, "--title=" + m_name->text().trimmed(),
                      "--pack-version=" + m_version->text().trimmed() };
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g) {
        for (int i = 0; i < m_tree->topLevelItem(g)->childCount(); ++i) {
            const auto* row = m_tree->topLevelItem(g)->child(i);
            if (row->checkState(0) == Qt::Unchecked && !row->data(0, ExportRequiredRole).toBool()) {
                args << "--exclude=" + row->data(0, ExportIdRole).toString();
                continue;
            }
            for (int f = 0; f < row->childCount(); ++f) {
                if (row->child(f)->checkState(0) != Qt::Checked) {
                    args << "--exclude=" + row->child(f)->data(0, ExportIdRole).toString();
                }
            }
        }
    }
    QJsonDocument result;
    if (runDialog(this, tr("Export Modpack"), addFlags(args << "--" << m_instance->id(), scopeOf(m_instance).mid(2)), &result)) {
        const auto path = result.object()["path"].toString(file);
        CustomMessageBox::selectable(this, tr("Export Modpack"),
                                     tr("The modpack was saved (%1):\n%2")
                                         .arg(QLocale().formattedDataSize(result.object()["bytes"].toInteger()), path),
                                     QMessageBox::Information)
            ->exec();
        QDialog::accept();
    }
}

// --------------------------------------------------------- ModCopiesDialog

namespace {
QString copyReason(const QString& reason)
{
    return reason == "update"    ? QObject::tr("Before updating")
           : reason == "install" ? QObject::tr("Before installing")
           : reason == "import"  ? QObject::tr("Before adding files")
           : reason == "remove"  ? QObject::tr("Before removing")
           : reason == "loader"  ? QObject::tr("Before changing LeviLamina")
           : reason == "restore" ? QObject::tr("Before going back")
                                 : reason;
}
}  // namespace

ModCopiesDialog::ModCopiesDialog(BedrockInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(tr("Go Back - %1").arg(instance->info().name));
    resize(720, 380);
    auto* layout = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("Choose the time to bring the mods back to. Their settings, whether they are on, and LeviLamina come back, too. "
                                "Worlds, packs and what mods saved during play stay as they are now."),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    m_tree = new QTreeWidget(this);
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setHeaderLabels({ tr("Time"), tr("Kept"), tr("Change"), tr("Size") });
    m_tree->header()->setStretchLastSection(false);
    for (int column = 0; column < 4; ++column) {
        m_tree->header()->setSectionResizeMode(column, column == 2 ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    }
    layout->addWidget(m_tree);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto* keep = new QCheckBox(tr("Keep a copy before mods are changed (the newest 5 per instance)"), this);
    keep->setChecked(APPLICATION->settings()->get("KeepModCopies").toBool());
    connect(keep, &QCheckBox::toggled, this, [](bool on) { APPLICATION->settings()->set("KeepModCopies", on); });
    layout->addWidget(keep);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_restore = buttons->addButton(tr("Go Back to This"), QDialogButtonBox::ActionRole);
    m_delete = buttons->addButton(tr("Delete"), QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_restore, &QPushButton::clicked, this, &ModCopiesDialog::restore);
    connect(m_delete, &QPushButton::clicked, this, &ModCopiesDialog::remove);
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &ModCopiesDialog::updateState);
    connect(m_instance, &BaseInstance::runningStatusChanged, this, &ModCopiesDialog::updateState);
    load();
}

void ModCopiesDialog::load()
{
    m_tree->clear();
    m_status->setText(tr("Loading..."));
    updateState();
    request(
        this, { "mod", "snapshots", "-i", m_instance->info().name },
        [this](const QJsonDocument& doc) {
            m_tree->clear();
            for (const auto& value : doc.array()) {
                const auto copy = value.toObject();
                QStringList changes;
                for (const auto& entry : copy["changes"].toArray()) {
                    const auto change = entry.toObject();
                    const auto from = change["from"].toString(), to = change["to"].toString();
                    auto text = plainName(change["name"].toString());
                    if (!from.isEmpty() && !to.isEmpty()) {
                        text += QString(" %1 \u2192 %2").arg(from, to);
                    } else if (!from.isEmpty() || !to.isEmpty()) {
                        text += ' ' + from + to;
                    }
                    changes << text;
                }
                const auto created = QDateTime::fromString(copy["created"].toString(), Qt::ISODateWithMs).toLocalTime();
                auto* item = new QTreeWidgetItem(
                    m_tree, { QLocale().toString(created, QLocale::ShortFormat), copyReason(copy["reason"].toString()), changes.join(", "),
                              QLocale().formattedDataSize(copy["size"].toInteger()) });
                item->setData(0, Qt::UserRole, copy["id"].toString());
                item->setToolTip(2, changes.join('\n'));
                item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
            }
            m_status->setText(m_tree->topLevelItemCount() == 0
                                  ? tr("Nothing kept yet. A copy is made by itself the next time you change mods or LeviLamina.")
                                  : QString());
            if (auto* first = m_tree->topLevelItem(0)) {
                m_tree->setCurrentItem(first);
            }
            updateState();
        },
        [this](const Error& error) { m_status->setText(error.text()); });
}

void ModCopiesDialog::updateState()
{
    const auto count = m_tree->selectedItems().size();
    m_restore->setEnabled(count == 1 && !m_instance->isRunning());
    m_restore->setToolTip(m_instance->isRunning() ? tr("Close the game first.") : QString());
    m_delete->setEnabled(count > 0);
    m_status->setVisible(!m_status->text().isEmpty());
}

void ModCopiesDialog::restore()
{
    const auto* item = m_tree->selectedItems().value(0);
    if (item == nullptr ||
        CustomMessageBox::selectable(this, tr("Go Back"),
                                     tr("Bring the mods of \"%1\" back to %2?").arg(m_instance->info().name, item->text(0)) + "\n\n" +
                                         tr("The mods as they are now are kept first, so you can undo this here as well."),
                                     QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
                ->exec() != QMessageBox::Yes) {
        return;
    }
    if (runDialog(this, tr("Go Back"),
                  { "mod", "rollback", "-i", m_instance->info().name, "--yes", "--", item->data(0, Qt::UserRole).toString() })) {
        accept();
    } else {
        load();
    }
}

void ModCopiesDialog::remove()
{
    QStringList ids;
    for (const auto* item : m_tree->selectedItems()) {
        ids << item->data(0, Qt::UserRole).toString();
    }
    if (ids.isEmpty() || CustomMessageBox::selectable(this, tr("Delete"), tr("Delete %1 kept copies? The mods in use are not touched.").arg(ids.size()),
                                                      QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                                 ->exec() != QMessageBox::Yes) {
        return;
    }
    runDialog(this, tr("Delete"), QStringList{ "mod", "forget", "-i", m_instance->info().name, "--yes", "--" } + ids);
    load();
}

}  // namespace Levi
