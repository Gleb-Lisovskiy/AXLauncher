// SPDX-FileCopyrightText: 2026 Kerilom <89039577+Gleb-Lisovskiy@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "minecraft/mod/LibraryIndex.h"
#include "ui/pages/modplatform/ModPage.h"
#include "ui/pages/modplatform/ResourcePackPage.h"
#include "ui/pages/modplatform/ShaderPackPage.h"
#include "ui/pages/modplatform/TexturePackPage.h"

namespace ResourceDownload {
// The dialogs live in this namespace too; declared here because including
// ResourceDownloadDialog.h would be circular, as it includes these pages back.
class ResourceDownloadDialog;

/** The local files library, shown as a tab in the ordinary resource dialog.
 *
 *  Looks like the Modrinth and CurseForge tabs and offers the same search, filtering and version
 *  selection, because it is driven by the same page and model classes. The one difference is the
 *  install step: the file is already on disk, so the page copies it instead of queueing a download.
 */
class LocalModPage : public ModPage {
    Q_OBJECT

   public:
    static LocalModPage* create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);

    LocalModPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);
};

/** Same idea for resource packs and shader packs, which have their own page base classes. */
class LocalResourcePackPage : public ResourcePackResourcePage {
    Q_OBJECT

   public:
    static LocalResourcePackPage* create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);

    LocalResourcePackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);
};

class LocalShaderPackPage : public ShaderPackResourcePage {
    Q_OBJECT

   public:
    static LocalShaderPackPage* create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);

    LocalShaderPackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);
};

/** Texture packs get their own tab as well, because the toolchain for them is different enough to
 *  be worth its own folder: a file put into texturepacks/ is a texture pack even though the modern
 *  format is the same as a resource pack's. */
class LocalTexturePackPage : public TexturePackResourcePage {
    Q_OBJECT

   public:
    static LocalTexturePackPage* create(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);

    LocalTexturePackPage(ResourceDownloadDialog* dialog, BaseInstance& instance, LibraryIndex* library);
};
}  // namespace ResourceDownload
