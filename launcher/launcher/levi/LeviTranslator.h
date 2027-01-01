// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QHash>
#include <QStringList>
#include <QTranslator>
#include <memory>

namespace Levi {

/// The translations that Prism does not have, for a language of Prism's list:
/// levi/lang/<language>.json (texts of this launcher, by the English text) and
/// levi/lang/errors/<language>.json (errors of the engine, by their code; made
/// by scripts/translations.py from the files of LeviLauncher).
///
/// A text that Prism uses in another place is taken from Prism's translation,
/// so it is there in every language Prism has.
class LeviTranslator : public QTranslator {
   public:
    LeviTranslator(const QString& language, const std::unique_ptr<QTranslator>* prism, const QString& root = ":/levi/lang/");

    bool isEmpty() const override { return m_texts.isEmpty() && m_contexts.isEmpty(); }
    QString translate(const char* context, const char* source, const char* disambiguation, int n) const override;

    /// The names of the files for a language, those that win last.
    static QStringList filesFor(const QString& language);

   private:
    const std::unique_ptr<QTranslator>* m_prism;
    QHash<QByteArray, QString> m_texts;
    QHash<QByteArray, QList<QByteArray>> m_contexts;
};

/// What the engine says it is doing, in the language of the launcher.
QString progressText(const QString& label);

}  // namespace Levi
