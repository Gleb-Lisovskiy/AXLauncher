#include "LocalModParseTask.h"

#include <qdcss.h>
#include <toml++/toml.h>
#include <QDir>
#include <QHash>
#include <QJsonArray>
#include <QFile>
#include <QTemporaryFile>
#include <QPixmap>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QString>
#include <algorithm>
#include <optional>

#include "Json.h"
#include "archive/ArchiveReader.h"
#include "minecraft/mod/ModDetails.h"
#include "settings/INIFile.h"

static const QRegularExpression s_newlineRegex("\r\n|\n|\r");

namespace ModUtils {

namespace {

/** Records a game version the metadata spelled out, dropping the placeholders that a mod built
 *  from unprocessed sources leaves behind ("${mcversion}"). */
void appendGameVersion(QStringList& versions, const QString& raw)
{
    const auto version = raw.trimmed();
    if (version.isEmpty() || version.contains('$') || version.contains('{'))
        return;
    if (!versions.contains(version))
        versions.append(version);
}

/** The same, for the shapes Fabric and Quilt write it in: one version, or a list to choose from. */
void appendGameVersions(QStringList& versions, const QJsonValue& value)
{
    if (value.isString()) {
        appendGameVersion(versions, value.toString());
    } else if (value.isArray()) {
        for (const auto& entry : value.toArray()) {
            if (entry.isString())
                appendGameVersion(versions, entry.toString());
        }
    }
}

}  // namespace

// NEW format
// https://github.com/MinecraftForge/FML/wiki/FML-mod-information-file/c8d8f1929aff9979e322af79a59ce81f3e02db6a

// OLD format:
// https://github.com/MinecraftForge/FML/wiki/FML-mod-information-file/5bf6a2d05145ec79387acc0d45c958642fb049fc
ModDetails ReadMCModInfo(const QByteArray& contents)
{
    auto getInfoFromArray = [](QJsonArray arr) -> ModDetails {
        if (!arr.at(0).isObject()) {
            return {};
        }
        ModDetails details;
        details.loader = ModPlatform::ModLoaderType::Forge;

        auto firstObj = arr.at(0).toObject();
        details.mod_id = firstObj.value("modid").toString();
        auto name = firstObj.value("name").toString();
        // NOTE: ignore stupid example mods copies where the author didn't even bother to change the name
        if (name != "Example Mod") {
            details.name = name;
        }
        details.version = firstObj.value("version").toString();
        appendGameVersions(details.game_versions, firstObj.value("mcversion"));
        auto homeurl = firstObj.value("url").toString().trimmed();
        if (!homeurl.isEmpty()) {
            // fix up url.
            if (!homeurl.startsWith("http://") && !homeurl.startsWith("https://") && !homeurl.startsWith("ftp://")) {
                homeurl.prepend("http://");
            }
        }
        details.homeurl = homeurl;
        details.description = firstObj.value("description").toString();
        QJsonArray authors = firstObj.value("authorList").toArray();
        if (authors.size() == 0) {
            // FIXME: what is the format of this? is there any?
            authors = firstObj.value("authors").toArray();
        }

        if (firstObj.contains("logoFile")) {
            details.icon_file = firstObj.value("logoFile").toString();
        }

        for (auto author : authors) {
            details.authors.append(author.toString());
        }

        if (details.mod_id.startsWith("mod_")) {
            details.mod_id = details.mod_id.mid(4);
        }

        auto addDep = [&details](QString dep) {
            // Strip FML's version markers and prefixes first: "Forge@[14,)" and "required-after:forge"
            // are the same pseudo-dependency as plain "Forge", just dressed up differently.
            if (dep.contains(":")) {
                dep = dep.section(":", 1);
            }
            if (dep.contains("@")) {
                dep = dep.section("@", 0, 0);
            }
            if (dep.startsWith("mod_")) {
                dep = dep.mid(4);
            }
            dep = dep.trimmed();
            if (dep.isEmpty()) {
                return;
            }
            // The loader itself and the game are not mods in the folder, so requiring them proves nothing.
            static const QStringList providedByLoader = { "forge", "minecraftforge", "minecraft", "java" };
            if (providedByLoader.contains(dep.toLower())) {
                return;
            }
            details.dependencies.append(dep);
        };

        if (firstObj.contains("requiredMods")) {
            for (auto dep : firstObj.value("requiredMods").toArray()) {
                addDep(dep.toString());
            }
        } else if (firstObj.contains("dependencies")) {
            for (auto dep : firstObj.value("dependencies").toArray()) {
                addDep(dep.toString());
            }
        }

        return details;
    };
    auto jsonDoc = Json::requireDocument(contents).value_or(QJsonDocument());
    // this is the very old format that had just the array
    if (jsonDoc.isArray()) {
        return getInfoFromArray(jsonDoc.array());
    } else if (jsonDoc.isObject()) {
        auto val = jsonDoc.object().value("modinfoversion");
        if (val.isUndefined()) {
            val = jsonDoc.object().value("modListVersion");
        }

        int version = val.toInt(-1);

        // Some mods set the number with "", so it's a String instead
        if (version < 0)
            version = val.toString("").toInt();

        if (version != 2) {
            qWarning() << QString(R"(The value of 'modListVersion' is "%1" (expected "2")! The file may be corrupted.)").arg(version);
            qWarning() << "The contents of 'mcmod.info' are as follows:";
            qWarning() << contents;
        }

        auto arrVal = jsonDoc.object().value("modlist");
        if (arrVal.isUndefined()) {
            arrVal = jsonDoc.object().value("modList");
        }
        if (arrVal.isArray()) {
            return getInfoFromArray(arrVal.toArray());
        }
    }
    return {};
}

// https://github.com/MinecraftForge/Documentation/blob/5ab4ba6cf9abc0ac4c0abd96ad187461aefd72af/docs/gettingstarted/structuring.md
ModDetails ReadMCModTOML(const QByteArray& contents)
{
    ModDetails details;
    details.loader = ModPlatform::ModLoaderType::Forge;

    toml::table tomlData;
#if TOML_EXCEPTIONS
    // Catch std::exception instead of toml::parse_error to work around
    // the latter not being caught here when compiled with libc++.
    // See https://github.com/PrismLauncher/PrismLauncher/issues/6047.
    try {
        tomlData = toml::parse(contents.toStdString());
    } catch ([[maybe_unused]] const std::exception& err) {
        return {};
    }
#else
    toml::parse_result result = toml::parse(contents.toStdString());
    if (!result) {
        return {};
    }
    tomlData = result.table();
#endif

    // array defined by [[mods]]
    auto tomlModsArr = tomlData["mods"].as_array();
    if (!tomlModsArr) {
        qWarning() << "Corrupted mods.toml? Couldn't find [[mods]] array!";
        return {};
    }

    // we only really care about the first element, since multiple mods in one file is not supported by us at the moment
    auto tomlModsTable0 = tomlModsArr->get(0);
    if (!tomlModsTable0) {
        qWarning() << "Corrupted mods.toml? [[mods]] didn't have an element at index 0!";
        return {};
    }
    auto modsTable = tomlModsTable0->as_table();
    if (!modsTable) {
        qWarning() << "Corrupted mods.toml? [[mods]] was not a table!";
        return {};
    }

    // mandatory properties - always in [[mods]]
    if (auto modIdDatum = (*modsTable)["modId"].as_string()) {
        details.mod_id = QString::fromStdString(modIdDatum->get());
    }
    if (auto versionDatum = (*modsTable)["version"].as_string()) {
        details.version = QString::fromStdString(versionDatum->get());
    }
    if (auto displayNameDatum = (*modsTable)["displayName"].as_string()) {
        details.name = QString::fromStdString(displayNameDatum->get());
    }
    if (auto descriptionDatum = (*modsTable)["description"].as_string()) {
        details.description = QString::fromStdString(descriptionDatum->get());
    }

    // optional properties - can be in the root table or [[mods]]
    QString authors = "";
    if (auto authorsDatum = tomlData["authors"].as_string()) {
        authors = QString::fromStdString(authorsDatum->get());
    } else if (auto authorsDatumMods = (*modsTable)["authors"].as_string()) {
        authors = QString::fromStdString(authorsDatumMods->get());
    }
    if (!authors.isEmpty()) {
        details.authors.append(authors);
    }

    QString homeurl = "";
    if (auto homeurlDatum = tomlData["displayURL"].as_string()) {
        homeurl = QString::fromStdString(homeurlDatum->get());
    } else if (auto homeurlDatumMods = (*modsTable)["displayURL"].as_string()) {
        homeurl = QString::fromStdString(homeurlDatumMods->get());
    }
    // fix up url.
    if (!homeurl.isEmpty() && !homeurl.startsWith("http://") && !homeurl.startsWith("https://") && !homeurl.startsWith("ftp://")) {
        homeurl.prepend("http://");
    }
    details.homeurl = homeurl;

    QString issueTrackerURL = "";
    if (auto issueTrackerURLDatum = tomlData["issueTrackerURL"].as_string()) {
        issueTrackerURL = QString::fromStdString(issueTrackerURLDatum->get());
    } else if (auto issueTrackerURLDatumMods = (*modsTable)["issueTrackerURL"].as_string()) {
        issueTrackerURL = QString::fromStdString(issueTrackerURLDatumMods->get());
    }
    details.issue_tracker = issueTrackerURL;

    QString license = "";
    if (auto licenseDatum = tomlData["license"].as_string()) {
        license = QString::fromStdString(licenseDatum->get());
    } else if (auto licenseDatumMods = (*modsTable)["license"].as_string()) {
        license = QString::fromStdString(licenseDatumMods->get());
    }
    if (!license.isEmpty())
        details.licenses.append(ModLicense(license));

    QString logoFile = "";
    if (auto logoFileDatum = tomlData["logoFile"].as_string()) {
        logoFile = QString::fromStdString(logoFileDatum->get());
    } else if (auto logoFileDatumMods = (*modsTable)["logoFile"].as_string()) {
        logoFile = QString::fromStdString(logoFileDatumMods->get());
    }
    details.icon_file = logoFile;

    auto parseDep = [&details](toml::array* dependencies) {
        static const QStringList ignoreModIds = { "", "forge", "neoforge", "minecraft", "java" };
        if (!dependencies) {
            return;
        }
        // NeoForge spells the kind of a dependency out; Forge only tells us whether it is mandatory.
        auto neoForgeDepType = [](toml::table* t) {
            auto type = (*t)["type"].as_string();
            return type ? std::optional<std::string>(type->get()) : std::nullopt;
        };
        auto isForgeDep = [](toml::table* t) {
            auto mandatory = (*t)["mandatory"].as_boolean();
            return mandatory && mandatory->get();
        };
        for (auto& dep : *dependencies) {
            auto dep_table = dep.as_table();
            if (!dep_table) {
                continue;
            }
            auto modId = (*dep_table)["modId"].as_string();
            if (!modId) {
                continue;
            }
            const auto id = QString::fromStdString(modId->get());

            // The range is what says whether an installed version actually satisfies the entry.
            // It is kept for ordinary dependencies and for incompatibilities alike: a mod that
            // refuses only old builds of another one must not be reported against a new build.
            QString versionRange;
            if (auto rangeDatum = (*dep_table)["versionRange"].as_string()) {
                versionRange = QString::fromStdString(rangeDatum->get()).trimmed();
            }
            const auto rangeKey = id.toLower();

            // The range a mod gives for Minecraft is the only thing in here that says which game
            // versions it can be loaded into, so it is kept rather than filtered out with the rest
            // of the pseudo-dependencies.
            if (id.compare("minecraft", Qt::CaseInsensitive) == 0) {
                appendGameVersion(details.game_versions, versionRange);
                continue;
            }
            if (ignoreModIds.contains(id)) {
                continue;
            }
            auto type = neoForgeDepType(dep_table);
            if ((type && *type == "required") || isForgeDep(dep_table)) {
                details.dependencies.append(id);
                if (!versionRange.isEmpty())
                    details.dependencyRanges.insert(rangeKey, versionRange);
            } else if (type && *type == "incompatible") {
                details.breaks.append(id);
                if (!versionRange.isEmpty())
                    details.breakRanges.insert(rangeKey, versionRange);
            }
        }
    };

    if (auto providesDatum = (*modsTable)["provides"].as_array()) {
        for (auto& prov : *providesDatum) {
            if (auto s = prov.as_string()) {
                details.provides.append(QString::fromStdString(s->get()));
            }
        }
    }

    if (tomlData.contains("dependencies")) {
        auto depValue = tomlData["dependencies"];
        if (auto array = depValue.as_array()) {
            parseDep(array);
        } else if (auto depTable = depValue.as_table()) {
            auto expectedKey = details.mod_id.toStdString();
            if (!depTable->contains(expectedKey)) {
                if (auto it = depTable->begin(); it != depTable->end()) {
                    expectedKey = it->first;
                }
            }
            if ((array = (*depTable)[expectedKey].as_array())) {
                parseDep(array);
            }
        }
    }

    return details;
}

// https://fabricmc.net/wiki/documentation:fabric_mod_json
ModDetails ReadFabricModInfo(const QByteArray& contents)
{
    auto jsonDoc = Json::requireDocument(contents).value_or(QJsonDocument());
    auto object = jsonDoc.object();
    auto schemaVersion = object.contains("schemaVersion") ? object.value("schemaVersion").toInt(0) : 0;

    ModDetails details;
    details.loader = ModPlatform::ModLoaderType::Fabric;

    details.mod_id = object.value("id").toString();
    details.version = object.value("version").toString();

    details.name = object.contains("name") ? object.value("name").toString() : details.mod_id;
    details.description = object.value("description").toString();

    if (schemaVersion >= 1) {
        QJsonArray authors = object.value("authors").toArray();
        for (auto author : authors) {
            if (author.isObject()) {
                details.authors.append(author.toObject().value("name").toString());
            } else {
                details.authors.append(author.toString());
            }
        }

        if (object.contains("contact")) {
            QJsonObject contact = object.value("contact").toObject();

            if (contact.contains("homepage")) {
                details.homeurl = contact.value("homepage").toString();
            }
            if (contact.contains("issues")) {
                details.issue_tracker = contact.value("issues").toString();
            }
        }

        if (object.contains("license")) {
            auto license = object.value("license");
            if (license.isArray()) {
                for (auto l : license.toArray()) {
                    if (l.isString()) {
                        details.licenses.append(ModLicense(l.toString()));
                    } else if (l.isObject()) {
                        auto obj = l.toObject();
                        details.licenses.append(ModLicense(obj.value("name").toString(), obj.value("id").toString(),
                                                           obj.value("url").toString(), obj.value("description").toString()));
                    }
                }
            } else if (license.isString()) {
                details.licenses.append(ModLicense(license.toString()));
            } else if (license.isObject()) {
                auto obj = license.toObject();
                details.licenses.append(ModLicense(obj.value("name").toString(), obj.value("id").toString(), obj.value("url").toString(),
                                                   obj.value("description").toString()));
            }
        }

        if (object.contains("icon")) {
            auto icon = object.value("icon");
            if (icon.isObject()) {
                auto obj = icon.toObject();
                // take the largest icon
                int largest = 0;
                QString bestIcon;
                for (const auto& key : obj.keys()) {
                    auto size = key.split('x').first().toInt();
                    if (size > largest) {
                        largest = size;
                        bestIcon = obj.value(key).toString();
                    }
                }
                if (!bestIcon.isEmpty()) {
                    details.icon_file = bestIcon;
                } else if (!obj.isEmpty()) {
                    // take the first
                    details.icon_file = obj.begin().value().toString();
                }
            } else if (icon.isString()) {
                details.icon_file = icon.toString();
            }
        }

        if (object.contains("depends")) {
            auto depends = object.value("depends");
            if (depends.isObject()) {
                auto obj = depends.toObject();
                for (auto key : obj.keys()) {
                    // Fabric spells the game version the mod wants as a dependency on "minecraft";
                    // "~1.20.1" and ">=1.20.1" both turn up here.
                    if (key == "minecraft") {
                        appendGameVersions(details.game_versions, obj.value(key));
                        continue;
                    }
                    if (key != "fabricloader" && key != "java" && !key.startsWith("fabric-")) {
                        details.dependencies.append(key);
                    }
                }
            }
        }

        if (object.contains("provides")) {
            auto provides = object.value("provides");
            if (provides.isArray()) {
                for (auto val : provides.toArray()) {
                    if (val.isString() && !val.toString().isEmpty())
                        details.provides.append(val.toString());
                    else if (val.isObject())
                        details.provides.append(val.toObject().value("id").toString());
                }
            } else if (provides.isObject()) {
                for (auto key : provides.toObject().keys()) {
                    if (!key.isEmpty())
                        details.provides.append(key);
                }
            }
        }

        // "conflicts" is the older spelling of the same thing
        for (auto key : { "breaks", "conflicts" }) {
            auto breaks = object.value(key);
            if (!breaks.isObject()) {
                continue;
            }
            for (auto modId : breaks.toObject().keys()) {
                if (modId != "fabricloader" && modId != "minecraft" && modId != "java" && !modId.startsWith("fabric-")) {
                    details.breaks.append(modId);
                }
            }
        }
    }
    return details;
}

// https://github.com/QuiltMC/rfcs/blob/master/specification/0002-quilt.mod.json.md
ModDetails ReadQuiltModInfo(const QByteArray& contents)
{
    ModDetails details;
    details.loader = ModPlatform::ModLoaderType::Quilt;

    auto parse = [&details, contents]() -> Result<> {
        TRY_INTO(const auto& object, Json::requireObject(contents, "quilt.mod.json"))
        auto schemaVersion = object.value("schema_version").toInt();

        // https://github.com/QuiltMC/rfcs/blob/be6ba280d785395fefa90a43db48e5bfc1d15eb4/specification/0002-quilt.mod.json.md
        if (schemaVersion != 1) {
            return {};
        }

        TRY_INTO(const auto& modInfo, Json::requireObject(object.value("quilt_loader"), "Quilt mod info"))
        TRY_INTO(details.mod_id, Json::requireString(modInfo.value("id"), "Mod ID"))
        TRY_INTO(details.version, Json::requireString(modInfo.value("version"), "Mod version"))

        auto modMetadata = modInfo.value("metadata").toObject();

        details.name = modMetadata.value("name").toString(details.mod_id);
        details.description = modMetadata.value("description").toString();

        auto modContributors = modMetadata.value("contributors").toObject();

        // We don't really care about the role of a contributor here
        details.authors += modContributors.keys();

        auto modContact = modMetadata.value("contact").toObject();

        if (modContact.contains("homepage")) {
            TRY_INTO(details.homeurl, Json::requireString(modContact.value("homepage")))
        }
        if (modContact.contains("issues")) {
            TRY_INTO(details.issue_tracker, Json::requireString(modContact.value("issues")))
        }

        if (modMetadata.contains("license")) {
            auto license = modMetadata.value("license");
            if (license.isArray()) {
                for (auto l : license.toArray()) {
                    if (l.isString()) {
                        details.licenses.append(ModLicense(l.toString()));
                    } else if (l.isObject()) {
                        auto obj = l.toObject();
                        details.licenses.append(ModLicense(obj.value("name").toString(), obj.value("id").toString(),
                                                           obj.value("url").toString(), obj.value("description").toString()));
                    }
                }
            } else if (license.isString()) {
                details.licenses.append(ModLicense(license.toString()));
            } else if (license.isObject()) {
                auto obj = license.toObject();
                details.licenses.append(ModLicense(obj.value("name").toString(), obj.value("id").toString(), obj.value("url").toString(),
                                                   obj.value("description").toString()));
            }
        }

        if (modMetadata.contains("icon")) {
            auto icon = modMetadata.value("icon");
            if (icon.isObject()) {
                auto obj = icon.toObject();
                // take the largest icon
                int largest = 0;
                for (const auto& key : obj.keys()) {
                    auto size = key.split('x').first().toInt();
                    largest = std::max(size, largest);
                }
                if (largest > 0) {
                    auto key = QString::number(largest) + "x" + QString::number(largest);
                    details.icon_file = obj.value(key).toString();
                } else {  // parsing the sizes failed
                    // take the first
                    if (auto it = obj.begin(); it != obj.end()) {
                        details.icon_file = it->toString();
                    }
                }
            } else if (icon.isString()) {
                details.icon_file = icon.toString();
            }
        }

        if (object.contains("depends")) {
            auto depends = object.value("depends");
            if (depends.isArray()) {
                auto array = depends.toArray();
                for (auto obj : array) {
                    QString modId;
                    if (obj.isString()) {
                        modId = obj.toString();
                    } else if (obj.isObject()) {
                        auto objValue = obj.toObject();
                        modId = objValue.value("id").toString();
                        if (objValue.contains("optional") && objValue.value("optional").toBool()) {
                            continue;
                        }
                        if (modId == "minecraft") {
                            appendGameVersions(details.game_versions, objValue.value("versions"));
                            continue;
                        }
                    } else {
                        continue;
                    }
                    if (modId != "minecraft" && modId != "java" && !modId.startsWith("quilt_")) {
                        details.dependencies.append(modId);
                    }
                }
            }
        }

        if (object.contains("provides")) {
            auto provides = object.value("provides");
            if (provides.isArray()) {
                for (auto obj : provides.toArray()) {
                    QString modId;
                    if (obj.isString()) {
                        modId = obj.toString();
                    } else if (obj.isObject()) {
                        modId = obj.toObject().value("id").toString();
                    } else {
                        continue;
                    }
                    if (!modId.isEmpty())
                        details.provides.append(modId);
                }
            }
        }

        // Quilt spells a forbidden mod the same way it spells a required one, only under
        // another name
        if (object.contains("breaks")) {
            auto breaks = object.value("breaks");
            if (breaks.isArray()) {
                for (auto obj : breaks.toArray()) {
                    QString modId;
                    if (obj.isString()) {
                        modId = obj.toString();
                    } else if (obj.isObject()) {
                        modId = obj.toObject().value("id").toString();
                    } else {
                        continue;
                    }
                    if (!modId.isEmpty() && modId != "minecraft" && modId != "java" && !modId.startsWith("quilt_")) {
                        details.breaks.append(modId);
                    }
                }
            }
        }

        return {};
    };
    auto result = parse();
    if (!result) {
        qWarning() << "Unable to parse mod info:" << result.error();
    }
    return details;
}

ModDetails ReadForgeInfo(const QByteArray& contents)
{
    ModDetails details;
    details.loader = ModPlatform::ModLoaderType::Forge;
    // Read the data
    details.name = "Minecraft Forge";
    details.mod_id = "Forge";
    details.homeurl = "http://www.minecraftforge.net/forum/";
    INIFile ini;
    if (!ini.loadFile(contents))
        return details;

    QString major = ini.get("forge.major.number", "0").toString();
    QString minor = ini.get("forge.minor.number", "0").toString();
    QString revision = ini.get("forge.revision.number", "0").toString();
    QString build = ini.get("forge.build.number", "0").toString();

    details.version = major + "." + minor + "." + revision + "." + build;
    return details;
}

ModDetails ReadLiteModInfo(const QByteArray& contents)
{
    ModDetails details;
    details.loader = ModPlatform::ModLoaderType::LiteLoader;
    auto jsonDoc = Json::requireDocument(contents).value_or(QJsonDocument());
    auto object = jsonDoc.object();
    if (object.contains("name")) {
        details.mod_id = details.name = object.value("name").toString();
    }
    if (object.contains("version")) {
        details.version = object.value("version").toString("");
    } else {
        details.version = object.value("revision").toString("");
    }
    details.mcversion = object.value("mcversion").toString();
    appendGameVersion(details.game_versions, details.mcversion);
    auto author = object.value("author").toString();
    if (!author.isEmpty()) {
        details.authors.append(author);
    }
    details.description = object.value("description").toString();
    details.homeurl = object.value("url").toString();
    return details;
}

// https://git.sleeping.town/unascribed/NilLoader/src/commit/d7fc87b255fc31019ff90f80d45894927fac6efc/src/main/java/nilloader/api/NilMetadata.java#L64
ModDetails ReadNilModInfo(const QByteArray& contents, QString fname)
{
    ModDetails details;

    QDCSS cssData = QDCSS(contents);
    auto name = cssData.get("@nilmod.name");
    auto desc = cssData.get("@nilmod.description");
    auto authors = cssData.get("@nilmod.authors");

    if (name->has_value()) {
        details.name = name->value();
    }
    if (desc->has_value()) {
        details.description = desc->value();
    }
    if (authors->has_value()) {
        details.authors.append(authors->value());
    }
    details.version = cssData.get("@nilmod.version")->value_or("?");

    details.mod_id = fname.remove(".nilmod.css");

    return details;
}

bool process(Mod& mod, ProcessingLevel level)
{
    switch (mod.type()) {
        case ResourceType::ZIPFILE:
            return processZIP(mod, level);
        case ResourceType::LITEMOD:
            return processLitemod(mod);
        default:
            qWarning() << "Invalid type" << mod.type() << "for mod parse task!";
            return false;
    }
}

namespace {
/** Compatibility shim for the pre-12 archive callback shape.
 *
 *  The older helpers below were written against a callback that reported "stop" through a bool
 *  reference. The archive reader now takes a Result<bool> callback instead; this adapts one to the
 *  other so the parsing logic can stay as it was. */
template <typename F>
void parseOld(MMCZip::ArchiveReader& zip, F&& fn)
{
    zip.parse([&fn](MMCZip::ArchiveReader::File* file) -> Result<bool> {
        bool stop = false;
        fn(file, stop);
        return stop;
    });
}

QByteArray readAllBytes(MMCZip::ArchiveReader::File* file)
{
    auto data = file->readAll();
    return data ? *data : QByteArray{};
}
}  // namespace

static QString resolveJarVersionPlaceholder(QString version, const QString& manifestVersion)
{
    if (version == "${file.jarVersion}" && !manifestVersion.isEmpty())
        return manifestVersion;
    return version;
}

static void collectNestedJarIdsAndProvides(ModDetails& details, const QString& filePath, const QString& outerManifestVersion = {})
{
    auto addProvided = [&details](const QString& id, const QString& version) {
        if (id.isEmpty())
            return;
        if (!details.provides.contains(id))
            details.provides.append(id);
        // The bundled mod's own version, which is not the version of the jar carrying it.
        if (!version.isEmpty() && !details.providedVersions.contains(id.toLower()))
            details.providedVersions.insert(id.toLower(), version);
    };

    MMCZip::ArchiveReader zip(filePath);
    QStringList nested;
    parseOld(zip, [&nested](MMCZip::ArchiveReader::File* file, bool&) {
        QString name = file->filename();
        if ((name.startsWith("META-INF/jars/") || name.startsWith("META-INF/jarjar/")) && name.endsWith(".jar")) {
            nested.append(name);
        }
        if (name == "META-INF/jarjar/metadata.json") {
            QByteArray md = readAllBytes(file);
            if (!md.isEmpty()) {
                try {
                    QJsonDocument doc = QJsonDocument::fromJson(md);
                    if (doc.isObject()) {
                        auto jars = doc.object().value("jars");
                        if (jars.isArray()) {
                            for (auto v : jars.toArray()) {
                                if (v.isObject()) {
                                    QString path = v.toObject().value("path").toString();
                                    if (!path.isEmpty() && path.endsWith(".jar") && !nested.contains(path))
                                        nested.append(path);
                                }
                            }
                        }
                    }
                } catch (...) {}
            }
        }
        file->skip();
        return true;
    });
    for (const auto& n : nested) {
        MMCZip::ArchiveReader innerZip(filePath);
        parseOld(innerZip, [&n, &details, &addProvided, &outerManifestVersion](MMCZip::ArchiveReader::File* file, bool& stop) {
            if (file->filename() == n) {
                QByteArray bytes = readAllBytes(file);
                if (!bytes.isEmpty()) {
                    QTemporaryFile tmp;
                    tmp.setAutoRemove(false);
                    if (tmp.open()) {
                        tmp.write(bytes);
                        tmp.flush();
                        tmp.close();
                        QString tmpPath = tmp.fileName();
                        MMCZip::ArchiveReader nested(tmpPath);
                        QString nestedManifestVersion;
                        parseOld(nested, [&details, &addProvided, &nestedManifestVersion, &outerManifestVersion](MMCZip::ArchiveReader::File* nf, bool& nstop) {
                            QString fn = nf->filename();
                            if (fn == "META-INF/MANIFEST.MF") {
                                QByteArray d = readAllBytes(nf);
                                if (!d.isEmpty()) {
                                    for (const auto& line : QString(d).split(s_newlineRegex)) {
                                        if (line.startsWith("Implementation-Version: ", Qt::CaseInsensitive)) {
                                            nestedManifestVersion = line.mid(QString("Implementation-Version: ").size()).trimmed();
                                            break;
                                        }
                                    }
                                }
                                if (nestedManifestVersion.isEmpty())
                                    nestedManifestVersion = outerManifestVersion;
                                nf->skip();
                                return false;
                            }
                            if (fn == "fabric.mod.json") {
                                QByteArray d = readAllBytes(nf);
                                if (!d.isEmpty()) {
                                    try {
                                        QJsonDocument doc = QJsonDocument::fromJson(d);
                                        if (doc.isObject()) {
                                            auto obj = doc.object();
                                            addProvided(obj.value("id").toString(), obj.value("version").toString());
                                            auto prov = obj.value("provides");
                                            if (prov.isArray()) for (auto v : prov.toArray()) {
                                                QString p;
                                                QString pv;
                                                if (v.isString()) {
                                                    p = v.toString();
                                                } else {
                                                    auto o = v.toObject();
                                                    p = o.value("id").toString();
                                                    pv = o.value("version").toString();
                                                }
                                                addProvided(p, pv);
                                            } else if (prov.isObject()) {
                                                auto o = prov.toObject();
                                                for (auto k : o.keys()) addProvided(k, o.value(k).toString());
                                            }
                                        }
                                    } catch (...) {}
                                }
                                nstop = true; return true;
                            } else if (fn == "quilt.mod.json") {
                                QByteArray d = readAllBytes(nf);
                                if (!d.isEmpty()) {
                                    try {
                                        QJsonDocument doc = QJsonDocument::fromJson(d);
                                        if (doc.isObject()) {
                                            auto ql = doc.object().value("quilt_loader").toObject();
                                            addProvided(ql.value("id").toString(), ql.value("version").toString());
                                            auto prov = ql.value("provides");
                                            if (prov.isArray()) for (auto v : prov.toArray()) {
                                                QString p;
                                                QString pv;
                                                if (v.isString()) {
                                                    p = v.toString();
                                                } else {
                                                    auto o = v.toObject();
                                                    p = o.value("id").toString();
                                                    pv = o.value("version").toString();
                                                }
                                                addProvided(p, pv);
                                            }
                                        }
                                    } catch (...) {}
                                }
                                nstop = true; return true;
                            } else if (fn == "META-INF/mods.toml" || fn == "META-INF/neoforge.mods.toml") {
                                QByteArray d = readAllBytes(nf);
                                if (!d.isEmpty()) {
                                    try {
                                        ModDetails nd = ReadMCModTOML(d);
                                        const QString manifestVersion = nestedManifestVersion.isEmpty() ? outerManifestVersion : nestedManifestVersion;
                                        nd.version = resolveJarVersionPlaceholder(nd.version, manifestVersion);
                                        addProvided(nd.mod_id, nd.version);
                                        for (auto p : nd.provides) {
                                            auto ver = nd.providedVersions.value(p.toLower());
                                            addProvided(p, ver.isEmpty() ? nd.version : ver);
                                        }
                                    } catch (...) {}
                                }
                                nstop = true; return true;
                            } else if (fn == "mcmod.info") {
                                QByteArray d = readAllBytes(nf);
                                if (!d.isEmpty()) {
                                    try {
                                        ModDetails nd = ReadMCModInfo(d);
                                        addProvided(nd.mod_id, nd.version);
                                    } catch (...) {}
                                }
                                nstop = true; return true;
                            }
                            nf->skip(); return true;
                        });
                        QFile::remove(tmpPath);
                    }
                }
                stop = true; return true;
            }
            file->skip(); return true;
        });
    }
}
/** The loaders a jar is built for, told from the metadata files it carries.
 *
 *  One jar can hold metadata for several loaders at once, so this walks the whole archive rather
 *  than trusting the single file that happened to be read first. */
QStringList detectLoaders(const QString& filePath)
{
    MMCZip::ArchiveReader zip(filePath);

    QStringList loaders;
    parseOld(zip, [&loaders](MMCZip::ArchiveReader::File* file, bool&) {
        auto path = file->filename();
        if (path == "fabric.mod.json")
            loaders << "fabric";
        else if (path == "quilt.mod.json")
            loaders << "quilt";
        else if (path == "META-INF/neoforge.mods.toml")
            loaders << "neoforge";
        else if (path == "META-INF/mods.toml" || path == "mcmod.info")
            loaders << "forge";
        else if (path == "litemod.json")
            loaders << "liteloader";
        else if (path == "META-INF/nil/mappings.json")
            loaders << "nilloader";

        file->skip();
        return true;
    });

    loaders.removeDuplicates();
    return loaders;
}

/** OptiFine carries no mcmod.info or mods.toml, so it is recognized by the tweaker it ships. Mods
 *  that depend on it call it "optifine", and without this it would always look like a missing mod. */
bool isOptiFine(const QString& filePath)
{
    MMCZip::ArchiveReader zip(filePath);
    bool found = false;
    parseOld(zip, [&found](MMCZip::ArchiveReader::File* file, bool& stop) {
        const auto path = file->filename();
        if (path == "optifine/OptiFineForgeTweaker.class" || path == "optifine/OptiFineTweaker.class") {
            found = true;
            stop = true;
        }
        file->skip();
        return true;
    });
    return found;
}

/** The version OptiFine puts in its file name, e.g. "1.12.2_HD_U_G5" out of
 *  "OptiFine_1.12.2_HD_U_G5.jar". Cosmetic only; the scanner never reads it. */
QString optifineVersionFromFileName(const QString& fileName)
{
    int start = fileName.indexOf("optifine", 0, Qt::CaseInsensitive);
    QString version = start >= 0 ? fileName.mid(start + 8) : fileName;
    while (version.startsWith('_') || version.startsWith('-'))
        version.remove(0, 1);
    return version;
}

/** A path as the archive stores it, cleaned the way ArchiveReader::exists() cleans it. */
QString normalizeArchivePath(QString path)
{
    path.replace('\\', '/');
    path = QDir::cleanPath(path);
    while (path.startsWith('/'))
        path.remove(0, 1);
    return path;
}

/** A mod's metadata names the icon it wants to show, but many jars leave that out and instead
 *  ship the namespace icon the game itself uses. When the named file is absent, fall back to
 *  assets/<mod id>/icon.png, then to assets/<mod id>/logo.png. The value stored is the archive's
 *  own spelling of the path because the icon is read back by exact name. */
void applyFallbackIcon(ModDetails& details, const QHash<QString, QString>& archiveFiles)
{
    if (!details.icon_file.isEmpty()) {
        if (auto it = archiveFiles.constFind(normalizeArchivePath(details.icon_file).toLower()); it != archiveFiles.constEnd()) {
            details.icon_file = it.value();
            return;
        }
    }

    if (details.mod_id.isEmpty())
        return;

    static const QStringList fallbackNames = { QStringLiteral("icon.png"), QStringLiteral("logo.png") };
    for (const auto& name : fallbackNames) {
        const QString fallback = normalizeArchivePath(QStringLiteral("assets/%1/%2").arg(details.mod_id, name));
        if (auto it = archiveFiles.constFind(fallback.toLower()); it != archiveFiles.constEnd()) {
            details.icon_file = it.value();
            return;
        }
    }
}

bool processZIP(Mod& mod, [[maybe_unused]] ProcessingLevel level)
{
    ModDetails details;

    MMCZip::ArchiveReader zip(mod.fileinfo().filePath());

    bool baseForgePopulated = false;
    bool isNilMod = false;
    bool isValid = false;
    QString manifestVersion = {};
    QByteArray nilData = {};
    QString nilFilePath = {};
    QStringList loaders;
    bool hasJarJar = false;
    bool isOptiFineJar = false;
    QHash<QString, QString> archiveFiles;

    auto noteLoader = [&loaders](const QString& loader) {
        if (!loaders.contains(loader))
            loaders.append(loader);
    };

    if (const auto result = zip.parse([&](MMCZip::ArchiveReader::File* file) -> Result<bool> {
            auto filePath = file->filename();
            if (file->isFile()) {
                const QString cleanedPath = normalizeArchivePath(filePath);
                archiveFiles.insert(cleanedPath.toLower(), cleanedPath);
            }

            if (filePath == "fabric.mod.json")
                noteLoader("fabric");
            else if (filePath == "quilt.mod.json")
                noteLoader("quilt");
            else if (filePath == "META-INF/neoforge.mods.toml")
                noteLoader("neoforge");
            else if (filePath == "META-INF/mods.toml" || filePath == "mcmod.info")
                noteLoader("forge");
            else if (filePath == "litemod.json")
                noteLoader("liteloader");
            else if (filePath == "META-INF/nil/mappings.json")
                noteLoader("nilloader");

            if (filePath == "META-INF/jarjar/metadata.json" ||
                ((filePath.startsWith("META-INF/jars/") || filePath.startsWith("META-INF/jarjar/")) && filePath.endsWith(".jar"))) {
                hasJarJar = true;
            }
            if (filePath == "optifine/OptiFineForgeTweaker.class" || filePath == "optifine/OptiFineTweaker.class") {
                isOptiFineJar = true;
            }

            if (filePath == "META-INF/mods.toml" || filePath == "META-INF/neoforge.mods.toml") {
                TRY_INTO(details, file->readAll().transform([](const auto& v) { return ReadMCModTOML(v); }))
                if (filePath == "META-INF/neoforge.mods.toml") {
                    details.loader = ModPlatform::ModLoaderType::NeoForge;
                }

                isValid = true;
                if (details.version == "${file.jarVersion}" && !manifestVersion.isEmpty()) {
                    details.version = manifestVersion;
                }
                baseForgePopulated = true;
                // Keep scanning: we still want loader/jarjar hints and a manifest that may appear later.
                return false;
            }
            if (filePath == "META-INF/MANIFEST.MF") {
                // quick and dirty line-by-line parser
                TRY_INTO(auto manifestLines, file->readAll().transform([](const auto& v) { return QString(v).split(s_newlineRegex); }));
                manifestVersion = "";
                for (auto& line : manifestLines) {
                    if (line.startsWith("Implementation-Version: ", Qt::CaseInsensitive)) {
                        manifestVersion = line.remove("Implementation-Version: ", Qt::CaseInsensitive);
                        break;
                    }
                }

                // some mods use ${projectversion} in their build.gradle, causing this mess to show up in MANIFEST.MF
                // also keep with forge's behavior of setting the version to "NONE" if none is found
                if (manifestVersion.contains("task ':jar' property 'archiveVersion'") || manifestVersion == "") {
                    manifestVersion = "NONE";
                }
                if (baseForgePopulated && (details.version.isEmpty() || details.version == "${file.jarVersion}")) {
                    details.version = manifestVersion;
                }
                TRY(file->skip());
                return false;
            }
            if (filePath == "mcmod.info") {
                TRY_INTO(details, file->readAll().transform([](const auto& v) { return ReadMCModInfo(v); }))
                isValid = true;
                TRY(file->skip());
                return false;
            }
            if (filePath == "quilt.mod.json") {
                TRY_INTO(details, file->readAll().transform([](const auto& v) { return ReadQuiltModInfo(v); }))
                isValid = true;
                TRY(file->skip());
                return false;
            }
            if (filePath == "fabric.mod.json") {
                TRY_INTO(details, file->readAll().transform([](const auto& v) { return ReadFabricModInfo(v); }))
                isValid = true;
                TRY(file->skip());
                return false;
            }
            if (filePath == "forgeversion.properties") {
                TRY_INTO(details, file->readAll().transform([](const auto& v) { return ReadForgeInfo(v); }))
                isValid = true;
                TRY(file->skip());
                return false;
            }
            if (filePath == "META-INF/nil/mappings.json") {
                // nilloader uses the filename of the metadata file for the modid, so we can't know the exact filename
                // thankfully, there is a good file to use as a canary so we don't look for nil meta all the time
                isNilMod = true;
                TRY(file->skip());
                return false;
            }
            // nilmods can shade nilloader to be able to run as a standalone agent - which includes nilloader's own meta file
            if (filePath.endsWith(".nilmod.css") && filePath != "nilloader.nilmod.css") {
                TRY_INTO(nilData, file->readAll())
                nilFilePath = filePath;
                return false;
            }
            TRY(file->skip());
            return false;
        }); !result) {
        qWarning() << "Could not parse mod zip:" << result.error();
        return false;
    }
    if (isNilMod && !nilFilePath.isEmpty()) {
        details = ReadNilModInfo(nilData, nilFilePath);
        isValid = true;
    }
    if (isValid) {
        details.local_loaders = loaders;
        if (details.local_loaders.isEmpty())
            details.local_loaders = { "java" };
        if (hasJarJar)
            collectNestedJarIdsAndProvides(details, mod.fileinfo().filePath(), manifestVersion);
        details.version = resolveJarVersionPlaceholder(details.version, manifestVersion);
        // Known universal/cross-loader mods that ship Fabric metadata but work on other loaders
        static const QStringList universalCrossLoader = { "xbob_modloader", "customskinloader-bootstrap" };
        if (universalCrossLoader.contains(details.mod_id)) {
            details.local_loaders = { "java" };
        }
        applyFallbackIcon(details, archiveFiles);
        mod.setDetails(details);
        return true;
    }
    // OptiFine has no metadata file to read, so give it the identity other mods know it by.
    if (isOptiFineJar) {
        details = {};
        details.mod_id = "optifine";
        details.name = "OptiFine";
        details.version = optifineVersionFromFileName(mod.fileinfo().completeBaseName());
        details.local_loaders = { "forge" };
        applyFallbackIcon(details, archiveFiles);
        mod.setDetails(details);
        return true;
    }
    // Fallback: if the jar only bundles mods via jarjar and has no root metadata, synthesize a mod
    // that provides the nested mod IDs so dependency checks work.
    if (hasJarJar) {
        ModDetails synthetic;
        synthetic.local_loaders = loaders;
        if (synthetic.local_loaders.isEmpty())
            synthetic.local_loaders = { "java" };
        collectNestedJarIdsAndProvides(synthetic, mod.fileinfo().filePath(), manifestVersion);
        if (!synthetic.provides.isEmpty()) {
            // Use the first provided mod ID as the mod id if none present; keep name/file-based
            synthetic.mod_id = synthetic.provides.first();
            synthetic.name = mod.fileinfo().baseName();
            // The wrapper carries no metadata of its own, so the bundled mod's version is the
            // only real one there is; "bundled" is just a marker for when even that is absent.
            synthetic.version = resolveJarVersionPlaceholder(synthetic.providedVersions.value(synthetic.mod_id.toLower()), manifestVersion);
            if (synthetic.version.isEmpty())
                synthetic.version = "bundled";
            static const QStringList universalCrossLoader = { "xbob_modloader", "customskinloader-bootstrap" };
            if (universalCrossLoader.contains(synthetic.mod_id)) {
                synthetic.local_loaders = { "java" };
            }
            applyFallbackIcon(synthetic, archiveFiles);
            mod.setDetails(synthetic);
            return true;
        }
    }
    return false;  // no valid mod found in archive
}

bool processLitemod(Mod& mod, [[maybe_unused]] ProcessingLevel level)
{
    ModDetails details;

    MMCZip::ArchiveReader zip(mod.fileinfo().filePath());

    if (const auto dataRes = zip.readFile("litemod.json"); dataRes) {
        details = ReadLiteModInfo(dataRes.value());
        details.local_loaders = { "liteloader" };

        mod.setDetails(details);
        return true;
    }

    return false;  // no valid litemod.json found in archive
}

/** Checks whether a file is valid as a mod or not. */
bool validate(QFileInfo file)
{
    Mod mod{ file };
    return ModUtils::process(mod, ProcessingLevel::BasicInfoOnly) && mod.valid();
}

bool processIconPNG(const Mod& mod, QByteArray&& raw_data, QPixmap* pixmap)
{
    auto img = QImage::fromData(raw_data);
    if (!img.isNull()) {
        *pixmap = mod.setIcon(img);
    } else {
        qWarning() << "Failed to parse mod logo:" << mod.iconPath() << "from" << mod.name();
        return false;
    }
    return true;
}

bool loadIconFile(const Mod& mod, QPixmap* pixmap)
{
    if (mod.iconPath().isEmpty()) {
        qWarning() << "No Iconfile set, be sure to parse the mod first";
        return false;
    }

    auto png_invalid = [&mod](const QString& reason) {
        qWarning() << "Mod at" << mod.fileinfo().filePath() << "does not have a valid icon:" << reason;
        return false;
    };

    switch (mod.type()) {
        case ResourceType::ZIPFILE: {
            MMCZip::ArchiveReader zip(mod.fileinfo().filePath());
            if (auto dataRes = zip.readFile(mod.iconPath()); dataRes) {
                bool icon_result = ModUtils::processIconPNG(mod, std::move(dataRes.value()), pixmap);

                if (!icon_result) {
                    return png_invalid("invalid png image");  // icon png invalid
                }
                return true;
            }
            return png_invalid("Failed to set '" + mod.iconPath() +
                               "' as current file in zip archive");  // could not set icon as current file.
        }
        case ResourceType::LITEMOD: {
            return png_invalid("litemods do not have icons");  // can lightmods even have icons?
        }
        default:
            return png_invalid("Invalid type for mod, can not load icon.");
    }
}

}  // namespace ModUtils

LocalModParseTask::LocalModParseTask(int token, ResourceType type, const QFileInfo& modFile)
    : Task(false), m_token(token), m_type(type), m_modFile(modFile), m_result(new Result())
{}

bool LocalModParseTask::abort()
{
    m_aborted.store(true);
    return true;
}

void LocalModParseTask::executeTask()
{
    Mod mod{ m_modFile };
    ModUtils::process(mod, ModUtils::ProcessingLevel::Full);

    // Preload icon off the UI thread to avoid blocking the view when it asks for icons.
    if (!m_aborted && !mod.iconPath().isEmpty()) {
        QPixmap pixmap;
        ModUtils::loadIconFile(mod, &pixmap);
    }

    m_result->details = mod.details();

    if (m_aborted)
        emitAborted();
    else
        emitSucceeded();
}
