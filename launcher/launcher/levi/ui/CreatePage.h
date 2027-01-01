// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QWidget>

#include "levi/ui/Dialogs.h"
#include "ui/pages/BasePage.h"

class NewInstanceDialog;
class QCheckBox;
class QRadioButton;

namespace Ui {
class CustomPage;
}

/// Prism's "Custom" page of New Instance: Minecraft builds and LeviLamina.
class LeviCreatePage : public QWidget, public BasePage {
    Q_OBJECT
   public:
    explicit LeviCreatePage(NewInstanceDialog* dialog, QWidget* parent = nullptr);
    ~LeviCreatePage() override;
    QString displayName() const override { return tr("Custom"); }
    QIcon icon() const override { return QIcon::fromTheme("minecraft"); }
    QString id() const override { return "levi"; }
    void openedImpl() override;

   private:
    void filterChanged();
    void updateLoaderList();
    void suggestCurrent();

    NewInstanceDialog* m_dialog;
    Ui::CustomPage* m_ui;
    QCheckBox* m_onlyLoader;
    QRadioButton* m_noLoader;
    QRadioButton* m_leviLamina;
    Levi::EngineVersionList m_games;
    std::unique_ptr<Levi::EngineVersionList> m_loaders;
    std::shared_ptr<Levi::EngineVersion> m_game;
    BaseVersion::Ptr m_loader;
    bool m_initialized = false;
};
