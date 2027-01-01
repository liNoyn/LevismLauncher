// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/BedrockInstance.h"

#include <QFile>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <utility>

#include "Application.h"
#include "FileSystem.h"
#include "MMCTime.h"
#include "launch/LaunchTask.h"
#include "launch/steps/QuitAfterGameStop.h"
#include "levi/Engine.h"
#include "ui/MainWindow.h"
#include "ui/dialogs/CustomMessageBox.h"

using Levi::InstanceInfo;

InstanceInfo InstanceInfo::fromJson(const QJsonObject& o)
{
    InstanceInfo info;
    info.name = o["name"].toString();
    info.gameVersion = o["gameVersion"].toString();
    info.channel = o["channel"].toString();
    info.type = o["type"].toString();
    info.loaderVersion = o["loaderVersion"].toString();
    info.logoPath = o["logoPath"].toString();
    info.path = QDir::fromNativeSeparators(o["path"].toString());
    info.isolated = o["isolated"].toBool();
    info.registered = o["registered"].toBool();
    info.running = o["running"].toBool();
    return info;
}

BedrockInstance::BedrockInstance(SettingsObject* globalSettings,
                                 std::unique_ptr<SettingsObject> settings,
                                 const QString& rootDir,
                                 InstanceInfo info)
    : MinecraftInstance(globalSettings, std::move(settings), rootDir), m_info(std::move(info))
{
    if (name() != m_info.name) {
        setName(m_info.name);
    }
    updateExternalRunning();
}

void BedrockInstance::setInfo(const InstanceInfo& info)
{
    if (m_info == info) {
        return;
    }
    m_info = info;
    if (name() != m_info.name) {
        setName(m_info.name);
    }
    updateExternalRunning();
    emit propertiesChanged();
}

void BedrockInstance::updateExternalRunning()
{
    if (launchController() == nullptr) {
        setRunning(m_info.running);
    }
}

QString BedrockInstance::channelName() const
{
    if (m_info.channel == "preview") {
        return tr("Preview");
    }
    if (m_info.channel == "beta") {
        return tr("Beta");
    }
    return tr("Release");
}

QString BedrockInstance::modsRoot() const
{
    return FS::PathCombine(m_info.path, "mods");
}

QStringList BedrockInstance::getLogFileSearchPaths()
{
    return { FS::PathCombine(m_info.path, "logs"), m_info.path };
}

QString BedrockInstance::getStatusbarDescription()
{
    QStringList parts;
    const auto version = QString("Minecraft %1").arg(m_info.gameVersion);
    parts << (m_info.channel == "release" ? version : QString("%1 (%2)").arg(version, channelName()));
    if (!m_info.loaderVersion.isEmpty()) {
        parts << tr("LeviLamina %1").arg(m_info.loaderVersion);
    }
    if (m_settings->get("ShowGameTime").toBool()) {
        const bool noDays = APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool();
        if (lastTimePlayed() > 0 && lastLaunch() > 0) {
            parts << tr("last played on %1 for %2")
                         .arg(QLocale().toString(QDateTime::fromMSecsSinceEpoch(lastLaunch()), QLocale::ShortFormat),
                              Time::prettifyDuration(lastTimePlayed(), noDays));
        }
        if (totalTimePlayed() > 0) {
            parts << tr("total played for %1").arg(Time::prettifyDuration(totalTimePlayed(), noDays));
        }
    }
    if (hasCrashed()) {
        parts << tr("has crashed.");
    }
    return parts.join(", ");
}

void BedrockInstance::populateLaunchMenu(QMenu* menu)
{
    auto* launch = menu->addAction(tr("&Launch"));
    launch->setEnabled(canLaunch());
    connect(launch, &QAction::triggered, this, [this] { APPLICATION->launch(this); });
    auto* loaderLog = menu->addAction(tr("Launch and show the &log"));
    loaderLog->setEnabled(canLaunch());
    connect(loaderLog, &QAction::triggered, this, [this] {
        if (APPLICATION->launch(this)) {
            APPLICATION->showInstanceWindow(this, "console");
        }
    });
}

LaunchTask* BedrockInstance::createLaunchTask(AuthSessionPtr, MinecraftTarget::Ptr target)
{
    updateRuntimeContext();
    m_launchProcess = LaunchTask::create(this);
    auto* task = m_launchProcess.get();
    task->appendStep(makeShared<Levi::LaunchGame>(task, this, std::move(target)));
    if (m_settings->get("QuitAfterGameStop").toBool()) {
        task->appendStep(makeShared<QuitAfterGameStop>(task));
    }
    emit launchTaskChanged(task);
    return task;
}

namespace Levi {

namespace {
constexpr qint64 LogHeadSize = 128;

QByteArray readHead(QFile& file)
{
    file.seek(0);
    return file.read(LogHeadSize);
}

/// The level in "[2026-12-27 22:33:41.113 IFO][Mod] text".
MessageLevel levelOf(const QString& line, MessageLevel previous)
{
    static const QRegularExpression s_prefix(R"(^\[[^\]]*\b(TRC|DBG|IFO|INF|WRN|ERR|FTL|CRT)\])");
    const auto match = s_prefix.match(line);
    if (!match.hasMatch()) {
        return previous;
    }
    const auto level = match.captured(1);
    if (level == "WRN") {
        return MessageLevel::Warning;
    }
    if (level == "ERR") {
        return MessageLevel::Error;
    }
    if (level == "FTL" || level == "CRT") {
        return MessageLevel::Fatal;
    }
    if (level == "DBG" || level == "TRC") {
        return MessageLevel::Debug;
    }
    return MessageLevel::Info;
}
}  // namespace

LaunchGame::LaunchGame(LaunchTask* parent, BedrockInstance* instance, MinecraftTarget::Ptr target)
    : LaunchStep(parent), m_instance(instance), m_target(std::move(target))
{
    m_logTimer.setInterval(500);
    connect(&m_logTimer, &QTimer::timeout, this, &LaunchGame::readGameLog);
}

void LaunchGame::executeTask()
{
    // Skip what an earlier run logged: only a replaced or grown file is new.
    m_logPath = FS::PathCombine(m_instance->gameRoot(), "logs", "latest.log");
    if (QFile file(m_logPath); file.open(QIODevice::ReadOnly)) {
        m_logHead = readHead(file);
        m_logPos = file.size();
    }
    m_instance->setRunning(true);
    start(false);
}

void LaunchGame::start(bool confirmed)
{
    m_confirmed = confirmed;
    QStringList args{ "launch", m_instance->info().name, "--wait-exit", "-v" };
    if (confirmed) {
        args << "--yes";
    }
    if (m_target && !m_target->world.isEmpty()) {
        args << "--world=" + m_target->world;
    } else if (m_target && !m_target->address.isEmpty()) {
        args << QString("--server=%1:%2").arg(m_target->address).arg(m_target->port);
    }
    m_engine = std::make_unique<EngineTask>(args);
    connect(m_engine.get(), &Task::status, this, [this](const QString& status) {
        setStatus(status);
        emit logLine(status, MessageLevel::Launcher);
    });
    connect(m_engine.get(), &EngineTask::logLine, this, [this](const QString& line) { emit logLine(line, MessageLevel::Launcher); });
    connect(m_engine.get(), &EngineTask::engineEvent, this, [this](const QString& name, const QJsonObject& data) {
        if (name != "running" || m_gameRunning) {
            return;
        }
        m_gameRunning = true;
        m_parent->setPid(data["pid"].toInteger(-1));
        m_instance->setMinecraftRunning(true);
        emit logLine(tr("Minecraft is running (process ID %1)").arg(m_parent->pid()), MessageLevel::Launcher);
        if (m_instance->settings()->get("CloseAfterLaunch").toBool()) {
            QApplication::closeAllWindows();
        }
    });
    connect(m_engine.get(), &Task::succeeded, this, [this] { onGameExited(0); });
    connect(m_engine.get(), &Task::failed, this, &LaunchGame::onEngineFailed);
    connect(m_engine.get(), &Task::aborted, this, [this] {
        stopFollowing();
        emit logLine(tr("Launch cancelled."), MessageLevel::Launcher);
        emitSucceeded();
    });
    m_logTimer.start();
    m_engine->start();
}

void LaunchGame::onEngineFailed()
{
    // The engine passes on the exit code of the game.
    const auto result = m_engine->result().object();
    if (result["state"].toString() == "exited") {
        onGameExited(result["exitCode"].toInt());
        return;
    }
    const auto error = m_engine->error();
    if (error.code == "ERR_CONFIRMATION_REQUIRED" && !m_confirmed && !m_killed) {
        auto question = error.message;
        question.remove("confirmation required: ");
        const auto reply = CustomMessageBox::selectable(QApplication::activeWindow(), tr("Launch"), question, QMessageBox::Question,
                                                        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
                               ->exec();
        if (reply == QMessageBox::Yes) {
            // The finished task is still emitting; replace it afterwards.
            QMetaObject::invokeMethod(this, [this] { start(true); }, Qt::QueuedConnection);
            return;
        }
    }
    stopFollowing();
    emit logLine(error.text(), MessageLevel::Fatal);
    emitFailed(error.text());
}

void LaunchGame::onGameExited(int exitCode)
{
    const bool wasRunning = m_gameRunning;
    stopFollowing();
    if (wasRunning && m_instance->settings()->get("CloseAfterLaunch").toBool()) {
        APPLICATION->showMainWindow();
    }
    if (exitCode == 0 || m_killed) {
        emit logLine(tr("Minecraft has exited."), MessageLevel::Launcher);
        emitSucceeded();
        return;
    }
    const auto code = QString("%1 (0x%2)").arg(exitCode).arg(static_cast<quint32>(exitCode), 8, 16, QChar('0'));
    emit logLine(tr("Minecraft exited with code %1").arg(code), MessageLevel::Fatal);
    m_instance->setCrashed(true);
    emitFailed(tr("Game crashed."));
}

void LaunchGame::stopFollowing()
{
    if (!m_logTimer.isActive()) {
        return;
    }
    readGameLog();
    m_logTimer.stop();
    m_parent->setPid(-1);
    if (std::exchange(m_gameRunning, false)) {
        m_instance->setMinecraftRunning(false);
    }
}

bool LaunchGame::abort()
{
    m_killed = true;
    if (!m_gameRunning) {
        return m_engine == nullptr || m_engine->abort();
    }
    request(this, { "process", "stop", m_instance->info().name, "--yes" }, {},
            [this](const Error& error) { emit logLine(error.text(), MessageLevel::Error); });
    return true;
}

void LaunchGame::readGameLog()
{
    QFile file(m_logPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const auto head = readHead(file);
    if (file.size() < m_logPos || !head.startsWith(m_logHead)) {
        m_logPos = 0;
        m_logRest.clear();
    }
    m_logHead = head;
    file.seek(m_logPos);
    const auto data = file.readAll();
    m_logPos += data.size();
    m_logRest += data;

    static const QRegularExpression s_ansi("\x1b\\[[0-9;]*m");
    auto level = MessageLevel(MessageLevel::Info);
    qsizetype start = 0;
    for (qsizetype end = m_logRest.indexOf('\n'); end >= 0; end = m_logRest.indexOf('\n', start)) {
        auto line = QString::fromUtf8(m_logRest.mid(start, end - start));
        while (line.endsWith('\r')) {
            line.chop(1);
        }
        line.remove(s_ansi);
        level = levelOf(line, level);
        emit logLine(line, level);
        start = end + 1;
    }
    m_logRest.remove(0, start);
}

}  // namespace Levi
