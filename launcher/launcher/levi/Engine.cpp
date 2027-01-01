// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/Engine.h"

#include <QRegularExpression>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <utility>

#include "Application.h"
#include "levi/LeviTranslator.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Levi {

namespace {

QStringList withDefaults(const QStringList& args)
{
    return addFlags(args, { "--json", "--no-input" });
}

/// Passes the proxy of the settings on; without one the engine uses the
/// system's.
void setProxy(QProcess& process)
{
    auto* settings = APPLICATION->settings();
    const auto type = settings->get("ProxyType").toString();
    if (type != "HTTP" && type != "SOCKS5") {
        return;
    }
    QUrl proxy;
    proxy.setScheme(type == "HTTP" ? "http" : "socks5");
    proxy.setHost(settings->get("ProxyAddr").toString());
    proxy.setPort(settings->get("ProxyPort").value<quint16>());
    proxy.setUserName(settings->get("ProxyUser").toString());
    proxy.setPassword(settings->get("ProxyPass").toString());
    if (!proxy.isValid() || proxy.host().isEmpty()) {
        return;
    }
    auto environment = QProcessEnvironment::systemEnvironment();
    const auto value = proxy.toString(QUrl::FullyEncoded);
    environment.insert("HTTPS_PROXY", value);
    environment.insert("HTTP_PROXY", value);
    process.setProcessEnvironment(environment);
}

void prepare(QProcess& process)
{
    process.setProgram(enginePath());
    setProxy(process);
#ifdef Q_OS_WIN
    // The engine is a console program; do not flash a console window.
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
#endif
}

Error parseError(const QJsonObject& object)
{
    return { object["code"].toString(), object["message"].toString(), object["hint"].toString(), 0, object["detail"].toString() };
}

/// Whether a command failed because something is already installed, and takes
/// --overwrite and --skip-existing.
bool canReplace(const Error& error, const QJsonDocument& result)
{
    if (error.hint.contains("--skip-existing")) {
        return true;
    }
    for (const auto& item : result.array()) {
        if (item.toObject()["error"].toObject()["hint"].toString().contains("--skip-existing")) {
            return true;
        }
    }
    return false;
}

Error startError(const QProcess& process)
{
    return { "ERR_ENGINE_START",
             QCoreApplication::translate("Levi", "The Levi engine could not be started: %1\n%2")
                 .arg(process.errorString(), QDir::toNativeSeparators(enginePath())),
             {},
             -1 };
}

}  // namespace

QStringList addFlags(QStringList args, const QStringList& flags)
{
    const auto end = args.indexOf("--");
    auto at = end < 0 ? args.size() : end;
    for (const auto& flag : flags) {
        args.insert(at++, flag);
    }
    return args;
}

QStringList keepingMods(QStringList args)
{
    return APPLICATION->settings()->get("KeepModCopies").toBool() ? addFlags(std::move(args), { "--snapshot" }) : args;
}

QString plainName(QString name)
{
    static const QRegularExpression s_code(QString(QChar(0x00a7)) + ".?");
    return name.remove(s_code).trimmed();
}

QString explain(const QString& message, const QString& detail, const QString& code)
{
    const auto tr = [](const char* text) { return QCoreApplication::translate("Levi", text); };
    static const QRegularExpression s_running(R"(^Minecraft is running \(PID ([\d, ]+)\); close it before changing)");
    static const QRegularExpression s_packs(R"(Minecraft is running \(PID ([\d, ]+)\) with the same data\.)");
    static const QRegularExpression s_servers(R"(Minecraft is running \(PID ([\d, ]+)\) with the same data\. The running game may write its own server list)");
    static const QRegularExpression s_loader(R"(requires github\.com/LiteLDev/LeviLamina ([^,]+), but no version of it fits)");
    static const QRegularExpression s_owner(R"(it would overwrite files that belong to other installed packages: .*?\(owned by ([^)]+)\))");
    if (const auto match = s_running.match(message); match.hasMatch()) {
        return tr("Minecraft is running (process %1) and uses this data. Close the game, then try again.").arg(match.captured(1));
    }
    if (const auto match = s_servers.match(message); match.hasMatch()) {
        return tr("Minecraft is running (process %1) and uses the same data.\n\nThe running game may write its own server list over this one."
                  "\n\nSave the server list anyway?")
            .arg(match.captured(1));
    }
    if (const auto match = s_packs.match(message); match.hasMatch()) {
        return tr("Minecraft is running (process %1) and uses the same data.\n\nThe change takes effect when the game is started again. It is "
                  "lost if you change the packs in the running game.\n\nChange the packs anyway?")
            .arg(match.captured(1));
    }
    static const QRegularExpression s_xbox(R"(\(XErr (\d+)\))");
    if (const auto match = s_xbox.match(message); match.hasMatch()) {
        const auto code = match.captured(1);
        const QString reason =
            code == "2148916233"   ? tr("This Microsoft account has no Xbox profile yet. Sign in at xbox.com once to create it, then try again.")
            : code == "2148916235" ? tr("Xbox Live is not available in the country of this account.")
            : code == "2148916236" || code == "2148916237" ? tr("This account needs an age verification at xbox.com.")
            : code == "2148916238" ? tr("This is the account of a child. An adult has to add it to a Microsoft family first.")
                                   : tr("Xbox Live refused this account.");
        return reason + "\n\n" + tr("Error code: %1").arg(code);
    }
    if (const auto match = s_loader.match(detail); match.hasMatch()) {
        return tr("This mod needs LeviLamina %1. Change the version of LeviLamina on the Version page first, then try again.")
            .arg(match.captured(1).trimmed());
    }
    if (const auto match = s_owner.match(detail); match.hasMatch()) {
        return tr("This mod has the same files as another one that is installed (%1). Remove that one first.").arg(match.captured(1));
    }
    if (code == "ERR_SNAPSHOT_NO_ORIGINAL") {
        return tr("LeviLamina was not installed at that time, and the original game file to go back to is missing. Nothing was changed.");
    }
    if (code == "ERR_SNAPSHOT_FAILED") {
        return tr("The mods could not be saved or brought back. Check that the game is closed and that there is enough disk space.");
    }
    if (code == "ERR_PATH_NOT_FOUND") {
        return tr("This folder does not exist yet. The game creates it when it needs it.");
    }
    if (code == "ERR_OPEN_ZIP" || code == "ERR_INVALID_MANIFEST" || code == "ERR_OPEN_MOD_PACKAGE" || code == "ERR_MANIFEST_NOT_FOUND" ||
        code == "ERR_INVALID_PACKAGE") {
        return tr("The file is broken, or it is not what its extension says. Nothing was imported from it.");
    }
    if (detail.contains("no CurseForge API key") || message.contains("no CurseForge API key")) {
        return tr("This needs a file from CurseForge, which this launcher cannot download. Nothing was changed.");
    }
    if (detail.contains("is not a valid archive")) {
        return tr("The file that the author of this mod published is broken, so it was not installed. Nothing was changed. Wait for a "
                  "new version, or tell the author.") +
               "\n\n" + detail.section(" of the package, so nothing was changed.", 1).trimmed();
    }
    if (detail.contains("Could not download") || detail.contains("could not obtain asset")) {
        return tr("The mod could not be downloaded. Check the network connection and try again. Nothing was changed.") + "\n\n" +
               detail.left(1000);
    }
    if (const auto known = code.toUtf8(); code.startsWith("ERR_")) {
        if (const auto text = tr(known.constData()); text != code) {
            return detail.isEmpty() ? text : text + "\n\n" + detail.left(1500);
        }
    }
    return message;
}

QString Error::text() const
{
    const QString original = message.isEmpty() ? code : message;
    QString out = explain(original, detail, code);
    if (out != original) {
        return out;
    }
    if (!out.isEmpty()) {
        out[0] = out[0].toUpper();
    }
    if (!detail.isEmpty() && !out.contains(detail)) {
        out += "\n\n" + detail.left(1500);
    }
    // Hints that name the command line do not help here
    if (!hint.isEmpty() && !hint.contains("LeviLauncher.exe") && !hint.contains(" -v") && !hint.contains("--")) {
        out += "\n\n" + hint;
    }
    return out;
}

QString enginePath()
{
    const QString custom = qEnvironmentVariable("LEVISM_ENGINE");
    if (!custom.isEmpty()) {
        return custom;
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath("levi-engine.exe");
}

QStringList itemErrors(const QJsonDocument& doc)
{
    QStringList out;
    for (const auto& value : doc.array()) {
        const auto item = value.toObject();
        const auto error = item["error"];
        if (error.isUndefined() || error.isNull()) {
            continue;
        }
        const auto object = error.toObject();
        const QString message =
            error.isObject() ? explain(object["message"].toString(), object["detail"].toString(), object["code"].toString()) : explain(error.toString());
        const QString name = item["name"].toString(item["item"].toString());
        if (!message.isEmpty()) {
            out << (name.isEmpty() ? message : QString("%1: %2").arg(name, message));
        }
    }
    return out;
}

EngineTask::EngineTask(QStringList args) : m_args(withDefaults(args))
{
    prepare(m_process);
    m_process.setArguments(m_args);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { m_stdout += m_process.readAllStandardOutput(); });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] { readErrorOutput(false); });
    connect(&m_process, &QProcess::finished, this, &EngineTask::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_error = startError(m_process);
            emitFailed(m_error.text());
        }
    });
}

EngineTask::~EngineTask()
{
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(2000);
    }
}

void EngineTask::executeTask()
{
    setAbortable(true);
    setProgress(0, 0);
    m_process.start();
}

bool EngineTask::abort()
{
    if (!isRunning() || m_process.state() == QProcess::NotRunning) {
        return true;
    }
    if (!m_aborting) {
        m_aborting = true;
        setStatus(tr("Cancelling..."));
        // The engine cleans up what it left unfinished, then exits.
        m_process.write("cancel\n");
        QTimer::singleShot(15000, this, [this] {
            if (m_process.state() != QProcess::NotRunning) {
                m_process.kill();
            }
        });
    }
    return true;
}

void EngineTask::readErrorOutput(bool atEnd)
{
    m_stderr += m_process.readAllStandardError();
    qsizetype start = 0;
    for (qsizetype end = m_stderr.indexOf('\n'); end >= 0; end = m_stderr.indexOf('\n', start)) {
        handleLine(m_stderr.mid(start, end - start).trimmed());
        start = end + 1;
    }
    m_stderr.remove(0, start);
    if (atEnd && !m_stderr.isEmpty()) {
        handleLine(std::exchange(m_stderr, {}).trimmed());
    }
}

void EngineTask::handleLine(const QByteArray& line)
{
    if (line.isEmpty()) {
        return;
    }
    const auto object = line.startsWith('{') ? QJsonDocument::fromJson(line).object() : QJsonObject();
    if (const auto value = object["progress"]; value.isObject()) {
        const auto progress = value.toObject();
        const auto label = progressText(progress["label"].toString());
        const auto done = progress["done"].toInteger();
        const auto total = progress["total"].toInteger();
        const auto unit = progress["unit"].toString();
        if (m_aborting) {
            return;
        }
        if (!label.isEmpty() && label != getStatus()) {
            setStatus(label);
        }
        const QLocale locale;
        QString details;
        if (unit == "bytes" && total > 0) {
            details = QString("%1 / %2").arg(locale.formattedDataSize(done), locale.formattedDataSize(total));
        } else if (unit == "bytes") {
            details = locale.formattedDataSize(done);
        } else if (unit != "percent" && total > 0) {
            details = QString("%1 / %2").arg(done).arg(total);
        }
        setDetails(details);
        setProgress(done, total);
    } else if (const auto value = object["event"]; value.isObject()) {
        const auto event = value.toObject();
        emit engineEvent(event["name"].toString(), event);
    } else if (const auto value = object["error"]; value.isObject()) {
        m_error = parseError(value.toObject());
    } else if (line.startsWith("warning: ")) {
        const auto text = QString::fromUtf8(line.mid(9));
        logWarning(text);
        emit logLine(text);
    } else {
        emit logLine(QString::fromUtf8(line));
    }
}

void EngineTask::onFinished(int exitCode, QProcess::ExitStatus status)
{
    m_stdout += m_process.readAllStandardOutput();
    readErrorOutput(true);
    m_result = QJsonDocument::fromJson(m_stdout);
    if (status == QProcess::NormalExit && exitCode == 0) {
        emitSucceeded();
        return;
    }
    if (m_aborting) {
        emitAborted();
        return;
    }
    m_error.exitCode = status == QProcess::NormalExit ? exitCode : -1;
    if (m_error.message.isEmpty()) {
        m_error.message = itemErrors(m_result).join("\n\n");
    }
    if (m_error.message.isEmpty()) {
        m_error.message = tr("The Levi engine stopped with exit code %1.").arg(m_error.exitCode);
    }
    emitFailed(m_error.text());
}

void request(QObject* context, const QStringList& args, ResultHandler onResult, ErrorHandler onError)
{
    auto* task = new EngineTask(args);
    task->setParent(context);
    QObject::connect(task, &Task::succeeded, context, [task, onResult = std::move(onResult)] {
        if (onResult) {
            onResult(task->result());
        }
    });
    QObject::connect(task, &Task::failed, context, [task, onError = std::move(onError)] {
        if (onError) {
            onError(task->error());
        }
    });
    QObject::connect(task, &Task::finished, task, &QObject::deleteLater);
    task->start();
}

bool requestSync(const QStringList& args, QJsonDocument* result, Error* error, int timeoutMs)
{
    QProcess process;
    prepare(process);
    process.setArguments(withDefaults(args));
    process.start();
    Error failure;
    if (!process.waitForStarted(timeoutMs)) {
        failure = startError(process);
    } else if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(2000);
        failure = { "ERR_ENGINE_TIMEOUT", QCoreApplication::translate("Levi", "The Levi engine did not answer in time."), {}, -1 };
    } else if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        for (const auto& line : process.readAllStandardError().split('\n')) {
            const auto object = QJsonDocument::fromJson(line).object();
            if (object["error"].isObject()) {
                failure = parseError(object["error"].toObject());
            }
        }
        if (failure.message.isEmpty()) {
            failure.message =
                QCoreApplication::translate("Levi", "The Levi engine stopped with exit code %1.").arg(process.exitCode());
        }
        failure.exitCode = process.exitCode();
    } else {
        if (result != nullptr) {
            *result = QJsonDocument::fromJson(process.readAllStandardOutput());
        }
        return true;
    }
    if (error != nullptr) {
        *error = failure;
    }
    return false;
}

namespace {
QStringList skippedItems(const QJsonDocument& doc)
{
    QStringList out;
    for (const auto& value : doc.array()) {
        const auto item = value.toObject();
        if (item["status"].toString() == "skipped") {
            const auto file = item["item"].toString();
            out << item["name"].toString(QFileInfo(file).fileName());
        }
    }
    return out;
}
}  // namespace

bool runDialog(QWidget* parent, const QString& title, QStringList args, QJsonDocument* result)
{
    bool offeredSignIn = args.startsWith("account");
    while (true) {
        EngineTask task(args);
        {
            ProgressDialog dialog(parent);
            dialog.setWindowTitle(title);
            dialog.showSkipButton();
            dialog.execWithTask(&task);
        }
        if (result != nullptr) {
            *result = task.result();
        }
        if (task.wasSuccessful()) {
            if (const auto warnings = task.warnings(); !warnings.isEmpty()) {
                CustomMessageBox::selectable(parent, QObject::tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->exec();
            }
            if (const auto skipped = skippedItems(task.result()); !skipped.isEmpty() && !args.contains("--skip-existing")) {
                CustomMessageBox::selectable(parent, title,
                                             QObject::tr("Not imported, because there already is one of the same name:") + "\n\n" +
                                                 skipped.join('\n'),
                                             QMessageBox::Information)
                    ->exec();
            }
            return true;
        }
        if (task.getState() == Task::State::AbortedByUser) {
            return false;
        }

        const auto& error = task.error();
        if (error.code == "ERR_CONFIRMATION_REQUIRED" && !args.contains("--yes")) {
            auto question = error.message;
            question.remove("confirmation required: ");
            question = explain(question);
            if (CustomMessageBox::selectable(parent, title, question, QMessageBox::Question, QMessageBox::Yes | QMessageBox::No,
                                             QMessageBox::No)
                    ->exec() != QMessageBox::Yes) {
                return false;
            }
            args = addFlags(args, { "--yes" });
            continue;
        }
        if (canReplace(error, task.result()) && !args.contains("--overwrite") && !args.contains("--skip-existing")) {
            const auto text = error.message + "\n\n" + QObject::tr("Replace what is already there?");
            const auto answer = CustomMessageBox::selectable(parent, title, text, QMessageBox::Question,
                                                             QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Cancel)
                                    ->exec();
            if (answer != QMessageBox::Yes && answer != QMessageBox::No) {
                return false;
            }
            args = addFlags(args, { answer == QMessageBox::Yes ? "--overwrite" : "--skip-existing" });
            continue;
        }
        if (error.exitCode == ExitAuth && !offeredSignIn) {
            offeredSignIn = true;
            const auto text = error.text() + "\n\n" + QObject::tr("Do you want to sign in to a Microsoft account now?");
            if (CustomMessageBox::selectable(parent, title, text, QMessageBox::Question, QMessageBox::Yes | QMessageBox::No,
                                             QMessageBox::Yes)
                        ->exec() != QMessageBox::Yes ||
                !runDialog(parent, QObject::tr("Sign in"), { "account", "login" })) {
                return false;
            }
            continue;
        }
        CustomMessageBox::selectable(parent, title, error.text(), QMessageBox::Critical)->exec();
        return false;
    }
}

}  // namespace Levi
