// SPDX-FileCopyrightText: 2026 Kerilom <89039577+Gleb-Lisovskiy@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "archive/ArchiveWriter.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/tasks/LocalModParseTask.h"

/* A jar's own metadata is where the game version it was built for lives, and the conflict check
 * reads it from there. Each loader writes that down differently, so each reader is asked here what
 * it makes of the shape that loader uses. */
class ModParseTest : public QObject {
    Q_OBJECT

   private slots:
    /** A jar can carry another mod inside it. The bundled mod has its own version, and that is the
     *  one a dependency range written for it has to be checked against later. */
    void readsTheVersionOfABundledJar()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Written as concatenated literals rather than a raw string: moc does not read the class
        // past a raw string that spans lines, and then no test slots exist at all.
        const QByteArray innerToml =
            "modLoader = \"javafml\"\n"
            "loaderVersion = \"[4,)\"\n"
            "[[mods]]\n"
            "modId = \"flywheel\"\n"
            "version = \"1.0.6\"\n";
        const QString innerPath = dir.filePath("flywheel.jar");
        {
            MMCZip::ArchiveWriter writer(innerPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("META-INF/neoforge.mods.toml", innerToml));
            QVERIFY(writer.close());
        }

        QFile inner(innerPath);
        QVERIFY(inner.open(QIODevice::ReadOnly));
        const auto innerData = inner.readAll();
        inner.close();

        const QByteArray outerToml =
            "modLoader = \"javafml\"\n"
            "loaderVersion = \"[0,)\"\n"
            "[[mods]]\n"
            "modId = \"create\"\n"
            "version = \"6.0.10\"\n"
            "[[dependencies.\"create\"]]\n"
            "modId = \"flywheel\"\n"
            "type = \"required\"\n"
            "versionRange = \"[1.0.0,2.0)\"\n";
        const QString outerPath = dir.filePath("create.jar");
        {
            MMCZip::ArchiveWriter writer(outerPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("META-INF/neoforge.mods.toml", outerToml));
            QVERIFY(writer.addFile("META-INF/jarjar/flywheel-1.0.6.jar", innerData));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(outerPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));

        const auto details = mod.details();
        QCOMPARE(details.provides, QStringList{ "flywheel" });
        QCOMPARE(details.providedVersions.value("flywheel"), QStringLiteral("1.0.6"));
        QCOMPARE(details.dependencyRanges.value("flywheel"), QStringLiteral("[1.0.0,2.0)"));
    }

    /** This is the shape a mod built for 1.20.1 carries when it is dropped into a 1.21.1 instance;
     *  "minecraft" must be read as the game version, not as a mod that has to be installed. */
    void readsTheGameVersionFabricAsksFor()
    {
        const auto details = ModUtils::ReadFabricModInfo(R"json({
            "schemaVersion": 1,
            "id": "mappet",
            "version": "1.0.0",
            "depends": {
                "fabricloader": ">=0.16.14",
                "minecraft": "~1.20.1",
                "java": ">=17",
                "fabric-api": "*",
                "blockbuster": ">=2.7.2-1.20.1"
            }
        })json");

        QCOMPARE(details.game_versions.size(), 1);
        QCOMPARE(details.game_versions.value(0), QStringLiteral("~1.20.1"));
        QCOMPARE(details.dependencies.size(), 1);
        QCOMPARE(details.dependencies.value(0), QStringLiteral("blockbuster"));
    }

    void readsAGameVersionFabricGivesAsAList()
    {
        const auto details = ModUtils::ReadFabricModInfo(R"json({
            "schemaVersion": 1,
            "id": "create",
            "version": "1.0.0",
            "depends": { "minecraft": [">=1.20.1", "<1.21"] }
        })json");

        QCOMPARE(details.game_versions.size(), 2);
        QCOMPARE(details.game_versions.value(0), QStringLiteral(">=1.20.1"));
        QCOMPARE(details.game_versions.value(1), QStringLiteral("<1.21"));
    }

    void readsTheGameVersionForgeAsksFor()
    {
        // Written out by hand rather than as a raw string: moc trips over ")" inside one.
        const QByteArray contents =
            "modLoader = \"javafml\"\n"
            "loaderVersion = \"[47,)\"\n"
            "license = \"MIT\"\n"
            "\n"
            "[[mods]]\n"
            "modId = \"create\"\n"
            "version = \"1.0.0\"\n"
            "\n"
            "[[dependencies.create]]\n"
            "modId = \"minecraft\"\n"
            "mandatory = true\n"
            "versionRange = \"[1.20.1,1.21)\"\n"
            "\n"
            "[[dependencies.create]]\n"
            "modId = \"forge\"\n"
            "mandatory = true\n"
            "versionRange = \"[47,)\"\n";

        const auto details = ModUtils::ReadMCModTOML(contents);

        QCOMPARE(details.game_versions.size(), 1);
        QCOMPARE(details.game_versions.value(0), QStringLiteral("[1.20.1,1.21)"));
        QVERIFY(details.dependencies.isEmpty());
    }

    /** Forge and NeoForge put a version range next to each dependency, and the conflict check has
     *  to keep it: an incompatibility with sodium is only an incompatibility for the builds inside
     *  the range. */
    void readsDependencyAndBreakVersionRanges()
    {
        const QByteArray contents =
            "modLoader = \"javafml\"\n"
            "\n"
            "[[mods]]\n"
            "modId = \"sable\"\n"
            "version = \"2.0.6\"\n"
            "\n"
            "[[dependencies.sable]]\n"
            "modId = \"neoforge\"\n"
            "type = \"required\"\n"
            "versionRange = \"[21.1.228,)\"\n"
            "\n"
            "[[dependencies.sable]]\n"
            "modId = \"create\"\n"
            "type = \"required\"\n"
            "versionRange = \"[6.0.10,6.1.0)\"\n"
            "\n"
            "[[dependencies.sable]]\n"
            "modId = \"sodium\"\n"
            "type = \"incompatible\"\n"
            "versionRange = \"(,0.8.12-alpha.2+mc1.21.1)\"\n";

        const auto details = ModUtils::ReadMCModTOML(contents);

        QCOMPARE(details.dependencies, QStringList{ "create" });
        QCOMPARE(details.dependencyRanges.value("create"), QStringLiteral("[6.0.10,6.1.0)"));
        QCOMPARE(details.breaks, QStringList{ "sodium" });
        QCOMPARE(details.breakRanges.value("sodium"), QStringLiteral("(,0.8.12-alpha.2+mc1.21.1)"));
    }

    /** A commented-out dependency block is not a dependency. Real mods.toml files leave whole
     *  blocks behind with a leading '#', and inline comments trail values such as versionRange. */
    void ignoresCommentedOutDependencies()
    {
        const QByteArray contents =
            "modLoader = \"javafml\"\n"
            "\n"
            "[[mods]]\n"
            "modId = \"asyncparticles\"\n"
            "version = \"21.1.4.14\"\n"
            "\n"
            "[[dependencies.asyncparticles]]\n"
            "modId = \"create\"\n"
            "type = \"incompatible\"\n"
            "versionRange = \"(,6.0.9]\" # only old builds\n"
            "\n"
            "#[[dependencies.asyncparticles]]\n"
            "#modId = \"mixinextras\"\n"
            "#mandatory = true\n"
            "#versionRange = \"[0.4.1,)\"\n"
            "\n"
            "#[[dependencies.asyncparticles]]\n"
            "#modId = \"mixinsquared\"\n"
            "#mandatory = true\n"
            "#versionRange = \"(0.1.999,)\"\n";

        const auto details = ModUtils::ReadMCModTOML(contents);

        QVERIFY(details.dependencies.isEmpty());
        QCOMPARE(details.breaks, QStringList{ "create" });
        QCOMPARE(details.breakRanges.value("create"), QStringLiteral("(,6.0.9]"));
        QVERIFY(!details.breakRanges.contains("mixinextras"));
        QVERIFY(!details.breakRanges.contains("mixinsquared"));
    }

    void readsTheGameVersionFromMcmodInfo()
    {
        const auto details = ModUtils::ReadMCModInfo(R"json([{
            "modid": "mappet",
            "name": "Mappet",
            "version": "1.0.0",
            "mcversion": "1.12.2"
        }])json");

        QCOMPARE(details.game_versions.size(), 1);
        QCOMPARE(details.game_versions.value(0), QStringLiteral("1.12.2"));
    }

    /** A mod built from unprocessed sources leaves the placeholder in, and it is not a version. */
    void ignoresAGameVersionThatIsStillAPlaceholder()
    {
        const auto details = ModUtils::ReadMCModInfo(R"json([{
            "modid": "mappet",
            "version": "1.0.0",
            "mcversion": "${mcversion}"
        }])json");

        QVERIFY(details.game_versions.isEmpty());
    }

    /** The game falls back to assets/<id>/icon.png for mods whose metadata names no logo. */
    void findsTheNamespaceIconWhenMetadataHasNone()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("fabric.mod.json",
                                   QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\"}")));
            QVERIFY(writer.addFile("assets/examplemod/icon.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(mod.details().icon_file, QStringLiteral("assets/examplemod/icon.png"));
    }

    /** The other name mods use for the namespace image is logo.png. */
    void findsTheNamespaceLogoWhenMetadataHasNone()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("fabric.mod.json",
                                   QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\"}")));
            QVERIFY(writer.addFile("assets/examplemod/logo.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(mod.details().icon_file, QStringLiteral("assets/examplemod/logo.png"));
    }

    /** A metadata icon that is not in the jar must not hide the namespace icon. */
    void fallsBackWhenTheNamedIconIsMissing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile(
                "fabric.mod.json",
                QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\",\"icon\":\"logo.png\"}")));
            QVERIFY(writer.addFile("assets/examplemod/icon.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(mod.details().icon_file, QStringLiteral("assets/examplemod/icon.png"));
    }

    /** An icon the metadata names and the jar actually contains still wins over the fallback. */
    void keepsTheIconTheMetadataNames()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile(
                "fabric.mod.json",
                QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\",\"icon\":\"logo.png\"}")));
            QVERIFY(writer.addFile("logo.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.addFile("assets/examplemod/icon.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(mod.details().icon_file, QStringLiteral("logo.png"));
        QVERIFY(mod.hasEmbeddedIcon());
    }

    /** A jar can name a logo it never shipped. Such a mod still needs the platform logo, so the
     *  refresh must not mistake the dangling name for an icon that is actually in the jar. */
    void doesNotTreatAMissingNamedIconAsEmbedded()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("META-INF/mods.toml",
                                   QByteArrayLiteral("modLoader=\"javafml\"\n"
                                                     "loaderVersion=\"[47,)\"\n"
                                                     "[[mods]]\n"
                                                     "modId=\"dynamictrees\"\n"
                                                     "version=\"1.0.0\"\n"
                                                     "displayName=\"Dynamic Trees\"\n"
                                                     "logoFile=\"dynamictrees.png\"\n")));
            QVERIFY(writer.addFile("logo.png", QByteArrayLiteral("not a real png")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(ModUtils::process(mod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(mod.iconPath(), QStringLiteral("dynamictrees.png"));
        QVERIFY(!mod.hasEmbeddedIcon());
    }

    /** A mod without an icon in its jar loads the platform logo stored beside its metadata, so the
     *  path has to be named after the metadata's slug rather than the jar. */
    void findsTheStoredPlatformIcon()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("fabric.mod.json",
                                   QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\"}")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };

        auto metadata = std::make_shared<Metadata::ModStruct>();
        metadata->slug = "examplemod.pw.toml";
        mod.setMetadata(std::move(metadata));

        QCOMPARE(mod.platformIconPath(), QDir(dir.path()).filePath(".index/examplemod.png"));
    }

    /** No metadata means there is no slug to name a platform logo after. */
    void hasNoPlatformIconPathWithoutMetadata()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString jarPath = dir.filePath("examplemod.jar");
        {
            MMCZip::ArchiveWriter writer(jarPath);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("fabric.mod.json",
                                   QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"examplemod\",\"version\":\"1.0.0\"}")));
            QVERIFY(writer.close());
        }

        Mod mod{ QFileInfo(jarPath) };
        QVERIFY(mod.platformIconPath().isEmpty());
    }

    /** The mod list filters on what the jar itself says it runs on, so the loader has to be known
     *  before any platform metadata is fetched. */
    void reportsTheLoaderTheJarDeclares()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString fabricJar = dir.filePath("fabricmod.jar");
        {
            MMCZip::ArchiveWriter writer(fabricJar);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("fabric.mod.json",
                                   QByteArrayLiteral("{\"schemaVersion\":1,\"id\":\"fabricmod\",\"version\":\"1.0.0\"}")));
            QVERIFY(writer.close());
        }

        const QString forgeJar = dir.filePath("forgemod.jar");
        {
            MMCZip::ArchiveWriter writer(forgeJar);
            QVERIFY(writer.open());
            QVERIFY(writer.addFile("META-INF/mods.toml",
                                   QByteArrayLiteral("modLoader=\"javafml\"\n"
                                                     "loaderVersion=\"[47,)\"\n"
                                                     "[[mods]]\n"
                                                     "modId=\"forgemod\"\n"
                                                     "version=\"1.0.0\"\n")));
            QVERIFY(writer.close());
        }

        Mod fabricMod{ QFileInfo(fabricJar) };
        QVERIFY(ModUtils::process(fabricMod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(fabricMod.loaderNames(), QStringList{ "fabric" });

        Mod forgeMod{ QFileInfo(forgeJar) };
        QVERIFY(ModUtils::process(forgeMod, ModUtils::ProcessingLevel::Full));
        QCOMPARE(forgeMod.loaderNames(), QStringList{ "forge" });
    }
};

QTEST_GUILESS_MAIN(ModParseTest)

#include "ModParse_test.moc"