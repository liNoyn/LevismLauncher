// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/LeviTranslator.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace Levi {

namespace {
QJsonObject readObject(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}
}  // namespace

QStringList LeviTranslator::filesFor(const QString& language)
{
    const auto key = language.section('@', 0, 0);
    if (key.startsWith("zh_") && key != "zh_CN" && !key.startsWith("zh_Hans")) {
        return { "zh_TW", key };  // never mixed with the simplified characters
    }
    QStringList out{ key.section('_', 0, 0) };
    if (out.first() == "pt") {
        out << "pt_BR";  // the only one there is
    }
    out << key;
    out.removeDuplicates();
    return out;
}

LeviTranslator::LeviTranslator(const QString& language, const std::unique_ptr<QTranslator>* prism, const QString& root) : m_prism(prism)
{
    for (const auto& name : filesFor(language)) {
        for (const auto& folder : { QString(), QString("errors/") }) {
            const auto texts = readObject(root + folder + name + ".json");
            for (auto it = texts.begin(); it != texts.end(); ++it) {
                m_texts.insert(it.key().toUtf8(), it.value().toString());
            }
        }
    }
    const auto contexts = readObject(root + "contexts.json");
    for (auto it = contexts.begin(); it != contexts.end(); ++it) {
        for (const auto& context : it.value().toArray()) {
            m_contexts[it.key().toUtf8()] << context.toString().toUtf8();
        }
    }
}

QString LeviTranslator::translate(const char* context, const char* source, const char* disambiguation, int n) const
{
    const auto key = QByteArray::fromRawData(source, static_cast<qsizetype>(qstrlen(source)));
    if (const auto text = m_texts.value(key); !text.isEmpty()) {
        return text;
    }
    if (m_prism != nullptr && *m_prism) {
        for (const auto& other : m_contexts.value(key)) {
            if (qstrcmp(other.constData(), context) == 0) {
                continue;
            }
            if (const auto text = (*m_prism)->translate(other.constData(), source, disambiguation, n); !text.isEmpty()) {
                return text;
            }
        }
    }
    return {};
}

QString progressText(const QString& label)
{
    struct Phase {
        const char* pattern;
        const char* text;
    };
    // The first that matches counts
    static const Phase s_phases[] = {
        { "Checking Minecraft licences", QT_TRANSLATE_NOOP("Levi", "Checking Minecraft licences") },
        { "Checking the game licence", QT_TRANSLATE_NOOP("Levi", "Checking the game licence") },
        { "Checking (\\d+) servers", QT_TRANSLATE_NOOP("Levi", "Checking %1 servers") },
        { "Checking( again)?", QT_TRANSLATE_NOOP("Levi", "Checking") },
        { "Reading the installed mod packages", QT_TRANSLATE_NOOP("Levi", "Reading the installed mod packages") },
        { "Reading the Minecraft build catalogue", QT_TRANSLATE_NOOP("Levi", "Reading the Minecraft build catalogue") },
        { "Backing up (.+)", QT_TRANSLATE_NOOP("Levi", "Backing up %1") },
        { "Comparing the backup with (.+)", QT_TRANSLATE_NOOP("Levi", "Comparing the backup with %1") },
        { "Restoring: .* \\((\\d+)/(\\d+)\\)", QT_TRANSLATE_NOOP("Levi", "Restoring (%1/%2)") },
        { "Restoring (.+)", QT_TRANSLATE_NOOP("Levi", "Restoring %1") },
        { "Cleaning (.+)", QT_TRANSLATE_NOOP("Levi", "Cleaning %1") },
        { "Extracting (.+) into instance (.+)", QT_TRANSLATE_NOOP("Levi", "Extracting %1 into instance %2") },
        { "Extracting", QT_TRANSLATE_NOOP("Levi", "Extracting") },
        { "Saving the instance settings", QT_TRANSLATE_NOOP("Levi", "Saving the instance settings") },
        { "Copying game data from (.+)", QT_TRANSLATE_NOOP("Levi", "Copying game data from %1") },
        { "Copying (.+)", QT_TRANSLATE_NOOP("Levi", "Copying %1") },
        { "Installing LeviLamina (\\S+)(?: on .+)?", QT_TRANSLATE_NOOP("Levi", "Installing LeviLamina %1") },
        { "Installing the modpack", QT_TRANSLATE_NOOP("Levi", "Installing the modpack") },
        { "Installing the Visual C\\+\\+ runtime", QT_TRANSLATE_NOOP("Levi", "Installing the Visual C++ runtime") },
        { "Installing (.+)", QT_TRANSLATE_NOOP("Levi", "Installing %1") },
        { "Searching CurseForge", QT_TRANSLATE_NOOP("Levi", "Searching CurseForge") },
        { "Loading the mod catalogue", QT_TRANSLATE_NOOP("Levi", "Loading the mod catalogue") },
        { "Loading the LeviLamina version list", QT_TRANSLATE_NOOP("Levi", "Loading the LeviLamina version list") },
        { "Loading (?:CurseForge|the files of) project \\d+", QT_TRANSLATE_NOOP("Levi", "Loading...") },
        { "Downloading (.+)", QT_TRANSLATE_NOOP("Levi", "Downloading %1") },
        { "Verifying download", QT_TRANSLATE_NOOP("Levi", "Verifying download") },
        { "Verifying (.+)", QT_TRANSLATE_NOOP("Levi", "Verifying %1") },
        { "Importing (.+)", QT_TRANSLATE_NOOP("Levi", "Importing %1") },
        { "Exporting (.+)", QT_TRANSLATE_NOOP("Levi", "Exporting %1") },
        { "Registering (.+) as Minecraft \\((.+)\\)", QT_TRANSLATE_NOOP("Levi", "Registering %1 as Minecraft (%2)") },
        { "Releasing the registration of (.+)", QT_TRANSLATE_NOOP("Levi", "Releasing the registration of %1") },
        { "Starting Minecraft.*", QT_TRANSLATE_NOOP("Levi", "Starting Minecraft") },
        { "Waiting for the game window", QT_TRANSLATE_NOOP("Levi", "Waiting for the game window") },
        { "Removing LeviLamina from (.+)", QT_TRANSLATE_NOOP("Levi", "Removing LeviLamina from %1") },
        { "Removing (.+)", QT_TRANSLATE_NOOP("Levi", "Removing %1") },
        { "Updating (.+) to (.+)", QT_TRANSLATE_NOOP("Levi", "Updating %1 to %2") },
        { "Keeping a copy of the mods of (.+)", QT_TRANSLATE_NOOP("Levi", "Keeping a copy of the mods of %1") },
        { "Bringing back the mods of (.+)", QT_TRANSLATE_NOOP("Levi", "Bringing back the mods of %1") },
        { "Looking up (.+)", QT_TRANSLATE_NOOP("Levi", "Looking up %1") },
    };
    static const auto s_patterns = [] {
        QList<QRegularExpression> out;
        for (const auto& phase : s_phases) {
            out << QRegularExpression(QRegularExpression::anchoredPattern(phase.pattern));
        }
        return out;
    }();
    for (qsizetype i = 0; i < s_patterns.size(); ++i) {
        const auto match = s_patterns[i].match(label);
        if (!match.hasMatch()) {
            continue;
        }
        const auto text = QCoreApplication::translate("Levi", s_phases[i].text);
        if (text == QLatin1String(s_phases[i].text)) {
            return label;  // English says more as it is
        }
        const auto arguments = match.capturedTexts().mid(1);
        return arguments.size() == 2   ? text.arg(arguments[0], arguments[1])
               : arguments.size() == 1 && text.contains("%1") ? text.arg(arguments[0])
                                       : text;
    }
    return label;
}

}  // namespace Levi
