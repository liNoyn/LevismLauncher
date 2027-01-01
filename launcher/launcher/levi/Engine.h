// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStringList>
#include <functional>

#include "tasks/Task.h"

class QWidget;

/// The front end's side of levi-engine.exe (engine/cmd/levi-engine): every
/// operation on Bedrock instances is one of its commands, run with --json.
namespace Levi {

struct Error {
    QString code;
    QString message;
    QString hint;
    int exitCode = 0;
    QString detail;  // what the package manager or Windows said

    /// Message for the user. Hints that name the command line are left out.
    QString text() const;
};

/// A question or an error of the engine in the words and language of this
/// launcher when it is a known one, else as it is.
QString explain(const QString& message, const QString& detail = {}, const QString& code = {});

/// The command, told to keep a copy of the mods first unless the user does not
/// want copies. See ModCopiesDialog.
QStringList keepingMods(QStringList args);

/// A name as the game shows it, without its formatting codes ("\u00a7a").
QString plainName(QString name);

/// Exit codes of the engine (engine/internal/cli/errors.go).
enum ExitCode { ExitConflict = 4, ExitAuth = 5 };

QString enginePath();

/// Adds flags to a command, before the "--" that ends its flags. Names, files
/// and other values from outside go after a "--", so that none is read as a flag.
QStringList addFlags(QStringList args, const QStringList& flags);

/// Runs one engine command. The JSON document it prints is result().
class EngineTask : public Task {
    Q_OBJECT
   public:
    explicit EngineTask(QStringList args);
    ~EngineTask() override;

    bool abort() override;

    const QJsonDocument& result() const { return m_result; }
    const Error& error() const { return m_error; }

   signals:
    /// A moment inside a running command, such as "running" during a launch.
    void engineEvent(QString name, QJsonObject data);
    /// A line of the engine's own log (only with -v), or a warning.
    void logLine(QString line);

   protected:
    void executeTask() override;

   private:
    void readErrorOutput(bool atEnd);
    void handleLine(const QByteArray& line);
    void onFinished(int exitCode, QProcess::ExitStatus status);

    QStringList m_args;
    QProcess m_process;
    QByteArray m_stdout;
    QByteArray m_stderr;
    QJsonDocument m_result;
    Error m_error;
    bool m_aborting = false;
};

using ResultHandler = std::function<void(const QJsonDocument&)>;
using ErrorHandler = std::function<void(const Error&)>;

/// Runs a command in the background. The handlers run on this thread, unless
/// context is destroyed first, which also stops the command.
void request(QObject* context, const QStringList& args, ResultHandler onResult, ErrorHandler onError = {});

/// Runs a short command and waits for it.
bool requestSync(const QStringList& args, QJsonDocument* result, Error* error, int timeoutMs = 20000);

/// Runs a command behind a progress dialog. Asks what the engine wants
/// confirmed, offers to sign in when it needs an account, and shows errors.
/// Returns whether the command succeeded.
bool runDialog(QWidget* parent, const QString& title, QStringList args, QJsonDocument* result = nullptr);

/// The errors of a list of per-item results ("name: message"), if any.
QStringList itemErrors(const QJsonDocument& doc);

}  // namespace Levi
