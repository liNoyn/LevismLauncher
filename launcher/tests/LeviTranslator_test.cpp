// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include <QCoreApplication>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTest>

#include <levi/LeviTranslator.h>

using Levi::LeviTranslator;

namespace {
/// Stands for the translations of Prism
class PrismTranslator : public QTranslator {
   public:
    bool isEmpty() const override { return false; }
    QString translate(const char* context, const char* source, const char*, int) const override
    {
        return QLatin1String(context) == "VersionPage" && QLatin1String(source) == "Install Loader" ? "from Prism" : QString();
    }
};

QString text(const LeviTranslator& translator, const char* source)
{
    return translator.translate("Levi", source, nullptr, -1);
}
}  // namespace

class LeviTranslatorTest : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { Q_INIT_RESOURCE(levi); }

    void test_files()
    {
        QCOMPARE(LeviTranslator::filesFor("ja"), QStringList({ "ja" }));
        QCOMPARE(LeviTranslator::filesFor("es_AR"), QStringList({ "es", "es_AR" }));
        QCOMPARE(LeviTranslator::filesFor("pt_PT"), QStringList({ "pt", "pt_BR", "pt_PT" }));
        QCOMPARE(LeviTranslator::filesFor("zh"), QStringList({ "zh" }));
        QCOMPARE(LeviTranslator::filesFor("zh_Hant_HK"), QStringList({ "zh_TW", "zh_Hant_HK" }));
        QCOMPARE(LeviTranslator::filesFor("en@pirate"), QStringList({ "en" }));
    }

    void test_texts()
    {
        const LeviTranslator ja("ja", nullptr);
        QCOMPARE(text(ja, "Backups"), "バックアップ");
        QVERIFY(!text(ja, "ERR_COPY_FAILED").isEmpty());
        QCOMPARE(text(ja, "no such text"), QString());
        QCOMPARE(text(LeviTranslator("fr_CA", nullptr), "Player"), "Joueur");
        QVERIFY(text(LeviTranslator("zh_Hant_HK", nullptr), "Game Data") != text(LeviTranslator("zh", nullptr), "Game Data"));
    }

    void test_prismTexts()
    {
        std::unique_ptr<QTranslator> prism;
        const LeviTranslator sv("sv", &prism);
        QVERIFY(!sv.isEmpty());
        QCOMPARE(text(sv, "Install Loader"), QString());  // not downloaded yet
        prism = std::make_unique<PrismTranslator>();
        QCOMPARE(text(sv, "Install Loader"), "from Prism");
        // Not asked again where Prism was asked already
        QCOMPARE(sv.translate("VersionPage", "Install Loader", nullptr, -1), QString());
    }

    void test_placeholders()
    {
        static const QRegularExpression s_mark("%(\\d|n)");
        const auto marks = [](const QString& s) {
            QStringList out;
            for (auto it = s_mark.globalMatch(s); it.hasNext();) {
                out << it.next().captured();
            }
            out.sort();
            return out;
        };
        int files = 0;
        for (QDirIterator it(":/levi/lang", { "*.json" }, QDir::Files); it.hasNext();) {
            const auto path = it.next();
            if (path.endsWith("contexts.json")) {
                continue;
            }
            ++files;
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const auto texts = QJsonDocument::fromJson(file.readAll()).object();
            QVERIFY2(!texts.isEmpty(), qPrintable(path));
            for (auto entry = texts.begin(); entry != texts.end(); ++entry) {
                QVERIFY2(marks(entry.key()) == marks(entry.value().toString()), qPrintable(path + ": " + entry.key()));
            }
        }
        QVERIFY(files >= 9);
    }

    void test_progress()
    {
        QCOMPARE(Levi::progressText("Installing LeviLamina 26.60.8 on My World"), "Installing LeviLamina 26.60.8 on My World");
        LeviTranslator de("de", nullptr);
        QCoreApplication::installTranslator(&de);
        QCOMPARE(Levi::progressText("Installing LeviLamina 26.60.8 on My World"), "LeviLamina 26.60.8 wird installiert");
        QCOMPARE(Levi::progressText("Installing MiniHUD 0.4.0"), "MiniHUD 0.4.0 wird installiert");
        QCOMPARE(Levi::progressText("Installing the modpack"), "Modpack wird installiert");
        QCOMPARE(Levi::progressText("Restoring: worlds 1.2 %2 (2/5)"), "Wird wiederhergestellt (2/5)");
        QCOMPARE(Levi::progressText("Updating %2 to 1.0"), "%2 wird auf 1.0 aktualisiert");
        QCOMPARE(Levi::progressText("Starting Minecraft 1.26 (GDK, release)"), "Minecraft wird gestartet");
        QCOMPARE(Levi::progressText("something else"), "something else");
        QCoreApplication::removeTranslator(&de);
    }
};

QTEST_GUILESS_MAIN(LeviTranslatorTest)

#include "LeviTranslator_test.moc"
