// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QMainWindow>
#include <functional>
#include <optional>

#include "levi/BedrockInstance.h"
#include "levi/Engine.h"
#include "ui/pages/BasePage.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QSortFilterProxyModel;
class QStandardItem;
class QStandardItemModel;
class QLabel;

namespace Ui {
class ExternalResourcesPage;
}

namespace Levi {

/// A page like Prism's Mods and Resource Packs pages (it uses their layout),
/// filled from an engine command that prints a list.
class ListPage : public QMainWindow, public BasePage {
    Q_OBJECT
   public:
    struct Column {
        QString title;
        std::function<QString(const QJsonObject&)> text;
        /// Value to sort by, when the text does not sort well.
        std::function<QVariant(const QJsonObject&)> sortKey = {};
        bool stretch = false;
        /// Only shown once chosen from the menu of the header.
        bool hidden = false;
        std::function<QIcon(const QJsonObject&)> icon = {};
    };

    ListPage(BedrockInstance* instance, QWidget* parent);
    ~ListPage() override;

    void openedImpl() override;
    void retranslate() override;

   protected:
    /// The engine command that lists the items.
    virtual QStringList listArgs() const { return {}; }
    /// The items, for a page that needs no command.
    virtual std::optional<QJsonArray> knownItems() const { return {}; }
    virtual QList<Column> columns() const = 0;
    virtual void updateActions() {}
    virtual QString emptyText() const { return tr("Nothing here yet."); }
    /// Files that can be dropped on the list or added: {"*.mcpack", ...}
    virtual QStringList filePatterns() const { return {}; }
    virtual void addFiles(const QStringList& files) { Q_UNUSED(files); }
    /// Name and description for the frame below the list.
    virtual QString itemName(const QJsonObject& item) const { return plainName(item["name"].toString()); }
    virtual QString itemDescription(const QJsonObject& item) const;
    virtual void itemActivated() {}

    /// Whether the header of the page counts the items, like Prism's Mods page.
    virtual bool countsItems() const { return false; }
    /// Whether the first item is selected at first.
    virtual bool preselects() const { return false; }

    /// Fills the tool bar: top, then bottom at its lower end. nullptr is a separator.
    void arrange(const QList<QAction*>& top, const QList<QAction*>& bottom);
    QAction* newAction(const QString& text, const QString& tip, std::function<void()> slot);
    QAction* newRefreshAction();
    /// Builds the columns; subclasses call it at the end of their constructor.
    void setup();
    void reload();
    /// runDialog on this instance, then reload.
    bool runAndReload(const QString& title, QStringList args);
    /// -i <instance>, and -p <player> once one was chosen.
    QStringList withInstance(QStringList args) const;
    QList<QJsonObject> selectedItems() const;
    /// values of key of the selected items
    QStringList selectedKeys(const QString& key) const;
    bool confirm(const QString& title, const QString& text);
    void browseFiles();

    BedrockInstance* m_instance;
    Ui::ExternalResourcesPage* m_ui;
    /// Set to show a check box in the first column.
    std::function<bool(const QJsonObject&)> m_checked;
    std::function<void(const QJsonObject&, bool)> m_onChecked;
    /// Addresses of the icon and of a second choice, for items without a file.
    std::function<QStringList(const QJsonObject&)> m_iconUrls;
    /// Set to show an icon before the name.
    std::function<QIcon(const QJsonObject&)> m_iconOf;
    int m_iconSize = 32;
    /// The column of the name: the check box has its own one before it, or not.
    int m_nameColumn = 0;

   private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showItems(const QJsonDocument& doc);
    void updateCounts();
    void showMessage(const QString& text);
    void showHeaderMenu(const QPoint& pos);
    QStringList localFiles(const QMimeData* data) const;

    QStandardItemModel* m_model;
    QSortFilterProxyModel* m_filter;
    bool m_loading = false;
    bool m_reloadAgain = false;
    bool m_filling = false;
};

/// The -i and -p arguments for an instance and the player chosen for it.
QStringList scopeOf(BedrockInstance* instance);
/// Asks whose data to show. Returns false when there is no choice.
bool choosePlayer(QWidget* parent, BedrockInstance* instance);

/// Game version and LeviLamina: Prism's Version page.
class VersionPage : public ListPage {
    Q_OBJECT
   public:
    explicit VersionPage(BedrockInstance* instance, QWidget* parent = nullptr);
    QString displayName() const override { return tr("Version"); }
    QIcon icon() const override;
    QString id() const override { return "version"; }

   protected:
    bool preselects() const override { return true; }
    std::optional<QJsonArray> knownItems() const override;
    QList<Column> columns() const override;
    void updateActions() override;
    QString itemDescription(const QJsonObject& item) const override;
    void itemActivated() override;

   private:
    void installLoader();
    QAction* m_changeVersion;
    QAction* m_remove;
    QAction* m_installLoader;
    QAction* m_register;
    QAction* m_unregister;
};

class ModsPage : public ListPage {
    Q_OBJECT
   public:
    explicit ModsPage(BedrockInstance* instance, QWidget* parent = nullptr);
    QString displayName() const override { return tr("Mods"); }
    QIcon icon() const override;
    QString id() const override { return "mods"; }

   protected:
    QStringList listArgs() const override { return withInstance({ "mod", "list" }); }
    QList<Column> columns() const override;
    void updateActions() override;
    QStringList filePatterns() const override;
    void addFiles(const QStringList& files) override;
    QString itemDescription(const QJsonObject& item) const override;

    bool countsItems() const override { return true; }

   private:
    void setEnabled(const QStringList& refs, bool enabled);
    void checkUpdates();
    void changeVersion();
    void setLocked(bool locked);
    QAction* m_lock;
    QAction* m_unlock;
    void exportList();
    QAction* m_changeVersion;
    QAction* m_exportList;
    QAction* m_copies;
};

class PacksPage : public ListPage {
    Q_OBJECT
   public:
    enum class Kind { Resource, Behavior, Skin };
    PacksPage(BedrockInstance* instance, Kind kind, QWidget* parent = nullptr);
    QString displayName() const override;
    QIcon icon() const override;
    QString id() const override;

   protected:
    QStringList listArgs() const override;
    QList<Column> columns() const override;
    void updateActions() override;
    QStringList filePatterns() const override { return { "*.mcpack", "*.mcaddon" }; }
    void addFiles(const QStringList& files) override;
    bool countsItems() const override { return true; }

   private:
    void setEnabled(const QStringList& paths, bool enabled);
    void useInWorld();
    QAction* m_useInWorld;
    QString kindName() const;
    QString folderKind() const;
    Kind m_kind;
};

class WorldsPage : public ListPage {
    Q_OBJECT
   public:
    explicit WorldsPage(BedrockInstance* instance, QWidget* parent = nullptr);
    QString displayName() const override { return tr("Worlds"); }
    QIcon icon() const override;
    QString id() const override { return "worlds"; }

   protected:
    QStringList listArgs() const override { return withInstance({ "world", "list", "--size" }); }
    QList<Column> columns() const override;
    void updateActions() override;
    QStringList filePatterns() const override { return { "*.mcworld", "*.mctemplate" }; }
    void addFiles(const QStringList& files) override;
    void itemActivated() override;

   private:
    void rename();
    void exportWorlds();
    void copyTo();
    void join();
    void openSettings();
    void duplicate();
    void resetIcon();
    QAction* m_join;
    QAction* m_packs;
    QAction* m_duplicate;
    QAction* m_resetIcon;
    QAction* m_copySeed;
    QAction* m_settings;
    QAction* m_rename;
    QAction* m_copy;
    QAction* m_export;
};

class BackupsPage : public ListPage {
    Q_OBJECT
   public:
    explicit BackupsPage(BedrockInstance* instance, QWidget* parent = nullptr);
    QString displayName() const override { return tr("Backups"); }
    QIcon icon() const override;
    QString id() const override { return "backups"; }

   protected:
    QStringList listArgs() const override;
    QList<Column> columns() const override;
    void updateActions() override;
    QString itemName(const QJsonObject& item) const override;

   private:
    void restore();
    QAction* m_restore;
};

/// The engine's own settings of an instance (`instance set`).
class GameSettingsPage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    explicit GameSettingsPage(BedrockInstance* instance, QWidget* parent = nullptr);
    QString displayName() const override { return tr("Game Settings"); }
    QIcon icon() const override;
    QString id() const override { return "game-settings"; }
    void openedImpl() override;
    bool apply() override;

   private:
    void load();
    QStringList changes() const;

    BedrockInstance* m_instance;
    QJsonObject m_loaded;
    QLabel* m_status;
    QWidget* m_form;
    QCheckBox* m_ownData;
    QCheckBox* m_console;
    QCheckBox* m_editor;
    QLineEdit* m_args;
    QPlainTextEdit* m_env;
};

}  // namespace Levi
