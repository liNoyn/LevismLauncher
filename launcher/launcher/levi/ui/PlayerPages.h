// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QJsonDocument>
#include <QMainWindow>
#include <QTimer>

#include "levi/BedrockInstance.h"
#include "levi/Engine.h"
#include "ui/pages/BasePage.h"

class QLabel;
class QStandardItem;
class QStandardItemModel;

namespace Ui {
class ServersPage;
class ScreenshotsPage;
}  // namespace Ui

namespace Levi {

class ServersModel;

/// Prism's Servers page on the server list of Bedrock.
class ServersPage : public QMainWindow, public BasePage {
    Q_OBJECT
   public:
    explicit ServersPage(BedrockInstance* instance, QWidget* parent = nullptr);
    ~ServersPage() override;

    QString displayName() const override { return tr("Servers"); }
    QIcon icon() const override;
    QString id() const override { return "servers"; }
    void openedImpl() override;
    void closedImpl() override;
    void retranslate() override;

   private:
    void load();
    void ping();
    void changed();
    /// Writes the list. With wait, returns once it is written.
    void save(bool wait);
    void showError(const QString& text);
    /// Asks whether to save although a game uses the list. Asks once.
    bool askWhileRunning(const Error& error);
    void updateState();
    int currentRow() const;
    void select(int row);
    void add();
    void remove();
    void move(int by);
    void join();

    BedrockInstance* m_instance;
    Ui::ServersPage* m_ui;
    ServersModel* m_model;
    QLabel* m_message;
    QTimer m_saveTimer;
    bool m_loaded = false;
    bool m_dirty = false;
    bool m_saveWhileRunning = false;
    int m_pingRound = 0;
};

/// Prism's Screenshots page. Bedrock keeps its pictures in numbered folders,
/// each picture with files of the same name beside it.
class ScreenshotsPage : public QMainWindow, public BasePage {
    Q_OBJECT
   public:
    explicit ScreenshotsPage(BedrockInstance* instance, QWidget* parent = nullptr);
    ~ScreenshotsPage() override;

    QString displayName() const override { return tr("Screenshots"); }
    QIcon icon() const override { return QIcon::fromTheme("screenshots"); }
    QString id() const override { return "screenshots"; }
    void openedImpl() override;
    void retranslate() override;

   private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void load();
    void show(const QJsonDocument& doc);
    void loadNextThumbnail();
    void updateState();
    QStringList selectedPaths() const;
    void copyImage();
    void copyFiles();
    void remove();
    void rename();
    void renamed(QStandardItem* item);

    BedrockInstance* m_instance;
    Ui::ScreenshotsPage* m_ui;
    QStandardItemModel* m_model;
    QLabel* m_message;
    QTimer m_thumbnails;
    int m_nextThumbnail = 0;
    bool m_filling = false;
};

}  // namespace Levi
