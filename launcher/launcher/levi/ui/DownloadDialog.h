// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QDialog>
#include <QHash>
#include <QJsonObject>
#include <QTimer>

#include "levi/BedrockInstance.h"
#include "ui/pages/BasePage.h"
#include "ui/pages/BasePageProvider.h"

class PageContainer;
class QComboBox;
class QDialogButtonBox;
class QProgressBar;
class QStandardItem;
class QStandardItemModel;

namespace Ui {
class ResourcePage;
}

namespace Levi {

class DownloadDialog;

/// Whether CurseForge is offered. It needs an API key of this launcher's own
/// (see engine/internal/curseforge/apikey.go).
inline constexpr bool HasCurseForge = false;

/// Prism's mod browser (search list, description, version), on one of the
/// engine's catalogues.
class CataloguePage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    struct Selection {
        QString id;
        QString name;
        QString versionId;
        QString versionName;
    };

    CataloguePage(BedrockInstance* instance, DownloadDialog* dialog);
    ~CataloguePage() override;
    void openedImpl() override;
    void retranslate() override;

    QList<Selection> selections() const { return m_selected.values(); }
    /// The engine command that installs a selection.
    virtual QStringList installCommand(const Selection& selection) const = 0;

   protected:
    struct Item {
        QString id;
        QString title;
        QString description;
        QString iconUrl;
        QString url;
        QString fallbackIconUrl = {};
    };
    static constexpr int PageSize = 30;

    virtual QStringList searchCommand(const QString& words, int page) const = 0;
    virtual QList<Item> parseSearch(const QJsonDocument& doc) const = 0;
    virtual void loadDetails(const Item& item) = 0;
    void showDetails(const QString& id, const QString& html, const QList<QPair<QString, QString>>& versions);
    bool isCurrent(const QString& id) const;
    void addSorts(const QList<QPair<QString, QString>>& sorts);
    QString sort() const;

    BedrockInstance* m_instance;
    Ui::ResourcePage* m_ui;
    QComboBox* m_category;

   private:
    void search();
    void loadMore();
    void currentChanged();
    void toggleCurrent();
    void updateSelectButton();
    void loadIcon(const Item& entry);

    DownloadDialog* m_dialog;
    QStandardItemModel* m_model;
    QProgressBar* m_progress;
    QTimer m_searchTimer;
    QObject* m_searchScope = nullptr;  // destroyed to drop a stale search
    int m_page = 0;
    bool m_loading = false;
    bool m_atEnd = false;
    QHash<QString, Selection> m_selected;
};

class ModCataloguePage : public CataloguePage {
    Q_OBJECT
   public:
    ModCataloguePage(BedrockInstance* instance, DownloadDialog* dialog);
    QString displayName() const override { return "LeviLamina"; }
    QIcon icon() const override { return QIcon::fromTheme("loadermods"); }
    QString id() const override { return "mods"; }
    QStringList installCommand(const Selection& selection) const override;

   protected:
    QStringList searchCommand(const QString& words, int page) const override;
    QList<Item> parseSearch(const QJsonDocument& doc) const override;
    void loadDetails(const Item& item) override;
};

class CurseForgePage : public CataloguePage {
    Q_OBJECT
   public:
    CurseForgePage(BedrockInstance* instance, DownloadDialog* dialog);
    QString displayName() const override { return "CurseForge"; }
    QIcon icon() const override { return QIcon::fromTheme("flame"); }
    QString id() const override { return "curseforge"; }
    QStringList installCommand(const Selection& selection) const override;

   protected:
    QStringList searchCommand(const QString& words, int page) const override;
    QList<Item> parseSearch(const QJsonDocument& doc) const override;
    void loadDetails(const Item& item) override;
};

class DownloadDialog : public QDialog, public BasePageProvider {
    Q_OBJECT
   public:
    DownloadDialog(BedrockInstance* instance, const QString& page, QWidget* parent);
    QString dialogTitle() override { return tr("Download content"); }
    QList<BasePage*> getPages() override;
    void selectionChanged();
    void accept() override;
    void reject() override;

   private:
    int selectedCount() const;

    BedrockInstance* m_instance;
    QList<CataloguePage*> m_pages;
    PageContainer* m_container = nullptr;
    QDialogButtonBox* m_buttons;
};

}  // namespace Levi
