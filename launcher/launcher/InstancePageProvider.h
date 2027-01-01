#pragma once
#include <FileSystem.h>
#include "levi/BedrockInstance.h"
#include "levi/Engine.h"
#include "levi/ui/InstancePages.h"
#include "levi/ui/PlayerPages.h"
#include <ui/pages/instance/DataPackPage.h>
#include "minecraft/MinecraftInstance.h"
#include "ui/pages/BasePage.h"
#include "ui/pages/BasePageProvider.h"
#include "ui/pages/instance/InstanceSettingsPage.h"
#include "ui/pages/instance/LogPage.h"
#include "ui/pages/instance/ManagedPackPage.h"
#include "ui/pages/instance/ModFolderPage.h"
#include "ui/pages/instance/NotesPage.h"
#include "ui/pages/instance/OtherLogsPage.h"
#include "ui/pages/instance/ResourcePackPage.h"
#include "ui/pages/instance/ScreenshotsPage.h"
#include "ui/pages/instance/ServersPage.h"
#include "ui/pages/instance/ShaderPackPage.h"
#include "ui/pages/instance/TexturePackPage.h"
#include "ui/pages/instance/VersionPage.h"
#include "ui/pages/instance/WorldListPage.h"

class InstancePageProvider : protected QObject, public BasePageProvider {
    Q_OBJECT
   public:
    explicit InstancePageProvider(MinecraftInstance* parent) { inst = parent; }

    virtual ~InstancePageProvider() = default;
    virtual QList<BasePage*> getPages() override
    {
        QList<BasePage*> values;
        values.append(new LogPage(inst));
        auto* bedrock = qobject_cast<BedrockInstance*>(inst);
        Q_ASSERT(bedrock != nullptr);
        values.append(new Levi::VersionPage(bedrock));
        values.append(new Levi::ModsPage(bedrock));
        values.append(new Levi::PacksPage(bedrock, Levi::PacksPage::Kind::Resource));
        values.append(new Levi::PacksPage(bedrock, Levi::PacksPage::Kind::Behavior));
        values.append(new Levi::PacksPage(bedrock, Levi::PacksPage::Kind::Skin));
        values.append(new NotesPage(inst));
        values.append(new Levi::WorldsPage(bedrock));
        values.append(new Levi::ServersPage(bedrock));
        values.append(new Levi::ScreenshotsPage(bedrock));
        values.append(new Levi::BackupsPage(bedrock));
        values.append(new Levi::GameSettingsPage(bedrock));
        values.append(new InstanceSettingsPage(inst));
        values.append(new OtherLogsPage("logs", tr("Other Logs"), "Other-Logs", inst));
        return values;
    }

    virtual QString dialogTitle() override { return tr("Edit Instance (%1)").arg(inst->name()); }

   protected:
    MinecraftInstance* inst;
};
