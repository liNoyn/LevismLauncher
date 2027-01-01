// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

#include "BaseVersionList.h"
#include "InstanceTask.h"
#include "levi/Engine.h"

class BedrockInstance;
class QTableWidget;
class QTreeWidget;
class QTableWidgetItem;
class QLabel;
class QLineEdit;
class QPushButton;

namespace Levi {

/// Asks for another instance; returns its name, or nothing.
QString chooseInstance(QWidget* parent, const QString& title, BedrockInstance* except);
/// Asks for a LeviLamina version for an instance; returns it, or nothing.
QString chooseLoaderVersion(QWidget* parent, const QString& instance);

/// Carries `instance create` arguments through Prism's New Instance dialog.
/// MainWindow runs them with runDialog; the task itself never starts.
class CreateInstanceTask : public InstanceTask {
    Q_OBJECT
   public:
    CreateInstanceTask(QStringList args, bool canCopyData) : m_args(std::move(args)), m_canCopyData(canCopyData) {}
    /// The full command, with the name and options chosen in the dialog.
    QStringList command() const;

   protected:
    void executeTask() override { emitFailed("CreateInstanceTask is not meant to run"); }

   private:
    QStringList m_args;
    bool m_canCopyData;
};

struct EngineVersion : public BaseVersion {
    EngineVersion(QString version, QString type, QJsonObject object)
        : m_version(std::move(version)), m_type(std::move(type)), data(std::move(object))
    {}
    QString descriptor() const override { return m_type.isEmpty() ? m_version : m_version + ' ' + m_type; }
    QString name() const override { return m_version; }
    QString typeString() const override { return m_type; }

    QString m_version;
    QString m_type;
    QJsonObject data;
};

/// A Prism version list filled by an engine command, newest first.
class EngineVersionList : public BaseVersionList {
    Q_OBJECT
   public:
    enum class Kind { Game, Loader };
    EngineVersionList(Kind kind, QStringList args, QObject* parent = nullptr);

    Task::Ptr getLoadTask(bool forceReload = false) override;
    bool isLoaded() const override { return m_loaded; }
    const BaseVersion::Ptr at(int i) const override { return m_versions.at(i); }
    int count() const override { return static_cast<int>(m_versions.size()); }
    void sortVersions() override {}
    RoleList providesRoles() const override;
    QVariant data(const QModelIndex& index, int role) const override;
    BaseVersion::Ptr getRecommended() const override;

   protected slots:
    void updateListData(QList<BaseVersion::Ptr> versions) override;

   private:
    Kind m_kind;
    QStringList m_args;
    QList<BaseVersion::Ptr> m_versions;
    bool m_loaded = false;
};

/// Shows and changes level.dat: `world get` and `world set`.
class WorldSettingsDialog : public QDialog {
    Q_OBJECT
   public:
    /// scope: the -i and -p arguments
    WorldSettingsDialog(QStringList scope, QString world, const QString& name, QWidget* parent);
    void accept() override;

   private:
    void addFields(const QJsonArray& fields, const QString& prefix);

    QStringList m_scope;
    QString m_world;
    QTableWidget* m_table;
    QLabel* m_status;
};

/// Turns the resource and behavior packs of one world on and off.
class WorldPacksDialog : public QDialog {
    Q_OBJECT
   public:
    /// scope: the -i and -p arguments
    WorldPacksDialog(QStringList scope, QString world, const QString& name, QWidget* parent);
    void accept() override;

   private:
    QStringList m_scope;
    QString m_world;
    QTreeWidget* m_tree;
    QLabel* m_status;
};

/// The copies of the mods from before they were changed: `mod snapshots`,
/// `mod rollback` and `mod forget`. Accepted once one was brought back.
class ModCopiesDialog : public QDialog {
    Q_OBJECT
   public:
    ModCopiesDialog(BedrockInstance* instance, QWidget* parent);

   private:
    void load();
    void updateState();
    void restore();
    void remove();

    BedrockInstance* m_instance;
    QTreeWidget* m_tree;
    QLabel* m_status;
    QPushButton* m_restore;
    QPushButton* m_delete;
};

/// Chooses what of an instance goes into a modpack, and writes it.
class ExportModpackDialog : public QDialog {
    Q_OBJECT
   public:
    ExportModpackDialog(BedrockInstance* instance, QWidget* parent);
    void accept() override;

   private:
    void fill(const QJsonArray& items);
    void updateState();

    BedrockInstance* m_instance;
    QLineEdit* m_name;
    QLineEdit* m_version;
    QTreeWidget* m_tree;
    QLabel* m_status;
    QPushButton* m_ok;
    bool m_filling = false;
};

}  // namespace Levi
