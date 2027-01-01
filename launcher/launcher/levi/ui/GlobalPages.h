// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QJsonObject>
#include <QWidget>

#include "ui/pages/BasePage.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

/// The Microsoft account of the engine, used to download Minecraft.
class LeviAccountPage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    explicit LeviAccountPage(QWidget* parent = nullptr);
    QString displayName() const override { return tr("Account"); }
    QIcon icon() const override;
    QString id() const override { return "accounts"; }
    void openedImpl() override;

   private:
    void refresh(bool online);

    QLabel* m_name;
    QLabel* m_licenses;
    QPushButton* m_signIn;
    QPushButton* m_signOut;
    QPushButton* m_check;
};

/// The engine's settings (`config`) and its check of this PC (`doctor`).
class LeviEnginePage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    explicit LeviEnginePage(QWidget* parent = nullptr);
    QString displayName() const override { return tr("Levi Engine"); }
    QIcon icon() const override;
    QString id() const override { return "levi-engine"; }
    void openedImpl() override;
    bool apply() override;

   private:
    void loadConfig();
    void runChecks();
    void fix();

    QJsonObject m_config;  // key: value, as loaded
    QLineEdit* m_dataRoot;
    QCheckBox* m_mirror;
    QLineEdit* m_githubProxy;
    QCheckBox* m_hooks;
    QLabel* m_version;
    QTreeWidget* m_checks;
    QPushButton* m_fix;
};
