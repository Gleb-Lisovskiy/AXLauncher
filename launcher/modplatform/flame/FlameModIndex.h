//
// Created by timoreo on 16/01/2022.
//

#pragma once

#include "Result.h"
#include "modplatform/ModIndex.h"

namespace FlameMod {

Result<> loadIndexedPackVersions(ModPlatform::IndexedPack& pack, const QJsonArray& arr);
Result<ModPlatform::IndexedVersion> loadIndexedPackVersion(const QJsonObject& obj, bool loadChangelog = false);

/** Builds the forgecdn URL for a file from its id and name.
 *
 * CurseForge omits downloadUrl from API responses for projects that do not allow downloads
 * through third-party launchers, but the CDN layout is deterministic:
 * https://edge.forgecdn.net/files/<first 4 digits of the id>/<rest>/<file name>
 * Returns an empty string if the inputs cannot produce a usable URL. */
QString guessDownloadUrl(const QString& fileId, const QString& fileName);
}  // namespace FlameMod
