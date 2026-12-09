// SPDX-FileCopyrightText: 2026 Kerilom <89039577+Gleb-Lisovskiy@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#include "LocalResourcePage.h"

#include "Application.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "modplatform/library/LibraryAPI.h"
#include "ui/dialogs/ResourceDownloadDialog.h"
#include "ui/widgets/ModFilterWidget.h"

using namespace ResourceDownload;

namespace {
/** Minecraft version the dialog was opened for. */
QString gameVersionOf(BaseInstance& instance)
{
    return static_cast<MinecraftInstance&>(instance).getPackProfile()->getComponentVersion("net.minecraft");
}

ResourceProviderData prepareLocal()
{
    return {
        .displayName = QObject::tr("Local Files"),
        .icon = QIcon::fromTheme("folder"),
        .id = "local",
        .metaEntryBase = "local",
        .debugName = "Local files",
    };
}
}  // namespace

/* None of these pages install anything themselves.
 *
 * The file is already on disk, so the only thing that differs from an online provider is where the
 * version's downloadUrl points: at a path rather than a URL. ResourceDownloadTask recognises that
 * and copies instead of downloading, which means the selection travels the ordinary route - it
 * shows up in the review box, runs with the rest of the queue under one progress bar, and cancelling
 * leaves nothing behind.
 */

/* --- Mods --- */

LocalModPage::LocalModPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
    : ModPage(dialog,
              instance,
              prepareLocal(),
              new LibraryAPI(library, LibraryIndex::Type::Mod, gameVersionOf(instance)),
              ModFilterWidget::create(&static_cast<MinecraftInstance&>(instance), false))
{}

LocalModPage* LocalModPage::create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
{
    return new LocalModPage(dialog, instance, library);
}

/* --- Resource packs --- */

LocalResourcePackPage::LocalResourcePackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
    : ResourcePackResourcePage(dialog, instance, prepareLocal(), new LibraryAPI(library, LibraryIndex::Type::ResourcePack, gameVersionOf(instance)))
{}

LocalResourcePackPage* LocalResourcePackPage::create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
{
    return new LocalResourcePackPage(dialog, instance, library);
}

/* --- Shader packs --- */

LocalShaderPackPage::LocalShaderPackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
    : ShaderPackResourcePage(dialog, instance, prepareLocal(), new LibraryAPI(library, LibraryIndex::Type::ShaderPack, gameVersionOf(instance)))
{}

LocalShaderPackPage* LocalShaderPackPage::create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
{
    return new LocalShaderPackPage(dialog, instance, library);
}

/* --- Texture packs --- */

LocalTexturePackPage::LocalTexturePackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
    : TexturePackResourcePage(dialog, instance, prepareLocal(), new LibraryAPI(library, LibraryIndex::Type::TexturePack, gameVersionOf(instance)))
{}

LocalTexturePackPage* LocalTexturePackPage::create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library)
{
    return new LocalTexturePackPage(dialog, instance, library);
}
