// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QTimer>
#include <memory>

#include "launch/LaunchStep.h"
#include "minecraft/MinecraftInstance.h"

namespace Levi {

class EngineTask;

/// What `instance list` says about an instance.
struct InstanceInfo {
    QString name;
    QString gameVersion;
    QString channel;  // release, beta, preview
    QString type;     // gdk, uwp
    QString loaderVersion;
    QString logoPath;
    QString path;
    bool isolated = false;
    bool registered = false;
    bool running = false;

    static InstanceInfo fromJson(const QJsonObject& object);
    bool operator==(const InstanceInfo&) const = default;
};

}  // namespace Levi

/// A Minecraft Bedrock instance of LeviLauncher.
///
/// The game, its mods and data are in info().path and belong to the engine.
/// instanceRoot() is only this launcher's own folder for the instance, with
/// what LeviLauncher does not know: icon, notes, playtime and shortcuts.
class BedrockInstance : public MinecraftInstance {
    Q_OBJECT
   public:
    BedrockInstance(SettingsObject* globalSettings,
                    std::unique_ptr<SettingsObject> settings,
                    const QString& rootDir,
                    Levi::InstanceInfo info);

    const Levi::InstanceInfo& info() const { return m_info; }
    void setInfo(const Levi::InstanceInfo& info);

    /// "GDK", "UWP"; "Release", "Preview", "Beta"
    QString typeName() const { return m_info.type.toUpper(); }
    QString channelName() const;

    QString gameRoot() const override { return m_info.path; }
    QString modsRoot() const override;
    QString instanceConfigFolder() const override { return modsRoot(); }
    QStringList getLogFileSearchPaths() override;
    QString getStatusbarDescription() override;
    QSet<QString> traits() const override { return {}; }
    void updateRuntimeContext() override {}
    void populateLaunchMenu(QMenu* menu) override;
    QList<Task::Ptr> createUpdateTask() override { return {}; }
    LaunchTask* createLaunchTask(AuthSessionPtr account, MinecraftTarget::Ptr targetToJoin) override;

   private:
    /// Follows a game that was not started by this launcher.
    void updateExternalRunning();

    Levi::InstanceInfo m_info;
};

namespace Levi {

/// Starts the game through the engine, shows the log of LeviLamina while it
/// runs, and ends when the game exits.
class LaunchGame : public LaunchStep {
    Q_OBJECT
   public:
    LaunchGame(LaunchTask* parent, BedrockInstance* instance, MinecraftTarget::Ptr target);

    bool canAbort() const override { return true; }
    bool abort() override;

   protected:
    void executeTask() override;

   private:
    void start(bool confirmed);
    void onEngineFailed();
    void onGameExited(int exitCode);
    void readGameLog();
    void stopFollowing();

    BedrockInstance* m_instance;
    MinecraftTarget::Ptr m_target;
    std::unique_ptr<EngineTask> m_engine;
    bool m_confirmed = false;
    bool m_gameRunning = false;
    bool m_killed = false;

    QTimer m_logTimer;
    QString m_logPath;
    QByteArray m_logHead;  // first bytes, to notice that the log was replaced
    qint64 m_logPos = 0;
    QByteArray m_logRest;
};

}  // namespace Levi
