// SPDX-FileCopyrightText: 2023 flowln <flowlnlnln@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#include "ModModel.h"

#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/mod/ModFolderModel.h"
#include "modplatform/ModIndex.h"
#include "modplatform/ResourceAPI.h"
#include "modplatform/ResourceType.h"
#include "ui/pages/modplatform/ResourceModel.h"

#include <QMessageBox>
#include <QModelIndex>
#include <QString>
#include <algorithm>
#include <utility>

namespace ResourceDownload {

ModModel::ModModel(BaseInstance& baseInst,
                   ResourceFolderModel* resourceList,
                   const ResourceAPI* api,
                   const QString& debugName,
                   QString metaEntryBase)
    : ResourceModel(resourceList, api)
    , m_baseInstance(baseInst)
    , m_debugName(debugName + " (Model)")
    , m_metaEntryBase(std::move(metaEntryBase))
{}

/******** Make data requests ********/

ResourceAPI::SearchArgs ModModel::createSearchArguments()
{
    auto* profile = static_cast<const MinecraftInstance&>(m_baseInstance).getPackProfile();

    Q_ASSERT(profile);
    Q_ASSERT(m_filter);

    std::optional<std::vector<Version>> versions{};
    std::optional<QStringList> categories{};
    auto loaders = profile->getSupportedModLoaders();

    // Version filter
    if (!m_filter->versions.empty()) {
        versions = m_filter->versions;
    }
    if (m_filter->loaders != 0U) {
        loaders = m_filter->loaders;
    }
    if (!m_filter->categoryIds.empty()) {
        categories = m_filter->categoryIds;
    }
    auto side = m_filter->side;

    auto sort = getCurrentSortingMethodByIndex();

    return {
        .type = ModPlatform::ResourceType::Mod,
        .offset = m_nextSearchOffset,
        .search = m_searchTerm,
        .sorting = sort,
        .loaders = loaders,
        .versions = versions,
        .side = side,
        .categoryIds = categories,
        .openSource = m_filter->openSource,
        .excludeDisclosureTypes = m_filter->excludeDisclosureTypes,
    };
}

ResourceAPI::VersionSearchArgs ModModel::createVersionsArguments(const QModelIndex& index)
{
    return createVersionsArgumentsFor(m_packs[index.row()], /*filtered=*/true);
}

ResourceAPI::VersionSearchArgs ModModel::createVersionsArgumentsFor(ModPlatform::IndexedPack::Ptr pack, bool filtered) const
{
    auto* profile = static_cast<const MinecraftInstance&>(m_baseInstance).getPackProfile();

    Q_ASSERT(profile);
    Q_ASSERT(m_filter);

    std::optional<std::vector<Version>> versions{};

    if (!filtered) {
        // Drop every instance-side constraint so the API answers with whatever the project has.
        std::optional<ModPlatform::ModLoaderTypes> noLoaders{};
        return { .pack = std::move(pack), .mcVersions = versions, .loaders = noLoaders, .resourceType = ModPlatform::ResourceType::Mod };
    }

    auto loaders = profile->getSupportedModLoaders();
    if (!m_filter->versions.empty())
        versions = m_filter->versions;
    if (m_filter->loaders != 0U)
        loaders = m_filter->loaders;

    return { .pack = std::move(pack), .mcVersions = versions, .loaders = loaders, .resourceType = ModPlatform::ResourceType::Mod };
}

void ModModel::versionRequestSucceeded(QVector<ModPlatform::IndexedVersion>& doc, const QVariant& pack, const QModelIndex& index)
{
    auto currentPack = data(index, Qt::UserRole).value<ModPlatform::IndexedPack::Ptr>();

    if (!currentPack || pack != currentPack->addonId) {
        return;
    }

    // The API filters by this instance's Minecraft version and mod loader before answering, so an
    // empty list here does not mean the project has no files at all. It means it ships none for
    // this combination, which is routine for mods that dropped a game version or were only ever
    // published for another loader. Retry unfiltered so the user sees what does exist instead of
    // an empty dropdown.
    if (doc.isEmpty() && !currentPack->unfilteredVersionsLoaded) {
        currentPack->unfilteredVersionsLoaded = true;
        requestUnfilteredVersions(index, std::move(currentPack));
        return;
    }

    ResourceModel::versionRequestSucceeded(doc, pack, index);
}

void ModModel::requestUnfilteredVersions(const QModelIndex& index, ModPlatform::IndexedPack::Ptr pack)
{
    auto args = createVersionsArgumentsFor(pack, /*filtered=*/false);
    auto addonId = pack->addonId;

    ResourceAPI::Callback<QVector<ModPlatform::IndexedVersion>> callbacks{};
    callbacks.onSucceed = [this, index, addonId](auto& doc) {
        if (!s_runningModels.constFind(this).value()) {
            return;
        }
        // Deliberately the base implementation: this list is the final answer, and going back
        // through ModModel would trigger the fallback again.
        ResourceModel::versionRequestSucceeded(doc, addonId, index);
    };
    callbacks.onFail = [](const QString& reason, int) {
        QMessageBox::critical(nullptr, tr("Error"), tr("A network error occurred. Could not load project versions: %1").arg(reason));
    };

    if (auto job = m_api->getProjectVersions(std::move(args), std::move(callbacks)); job) {
        runInfoJob(job);
    }
}

void ModModel::searchWithTerm(const QString& term, unsigned int sort, bool filterChanged)
{
    if (m_searchTerm == term && m_searchTerm.isNull() == term.isNull() && m_currentSortIndex == sort && !filterChanged) {
        return;
    }

    setSearchTerm(term);
    m_currentSortIndex = sort;

    refresh();
}

namespace {

bool checkSide(ModPlatform::SideType filter, ModPlatform::SideType value)
{
    return (filter != ModPlatform::SideType::ClientSide && filter != ModPlatform::SideType::ServerSide) ||
           (value != ModPlatform::SideType::ClientSide && value != ModPlatform::SideType::ServerSide) || filter == value;
}
}  // namespace

bool ModModel::checkFilters(ModPlatform::IndexedPack::Ptr pack)
{
    if (!m_filter) {
        return true;
    }
    return !(m_filter->hideInstalled && isPackInstalled(pack)) && checkSide(m_filter->side, pack->side);
}

bool ModModel::checkVersionFilters(const ModPlatform::IndexedVersion& v)
{
    if (!m_filter) {
        return true;
    }
    auto loaders = static_cast<MinecraftInstance&>(m_baseInstance).getPackProfile()->getSupportedModLoaders();
    if (m_filter->loaders != 0U) {
        loaders = m_filter->loaders;
    }
    return (!optedOut(v) &&                                                                   // is opted out(aka curseforge download link)
            (!loaders.has_value() || !v.loaders || ((loaders.value() & v.loaders) != 0U)) &&  // loaders
            checkSide(m_filter->side, v.side) &&                                              // side
            (m_filter->releases.empty() ||                                                    // releases
             std::find(m_filter->releases.cbegin(), m_filter->releases.cend(), v.versionType) != m_filter->releases.cend()) &&
            m_filter->checkMcVersions(v.mcVersion));  // mcVersions
}

}  // namespace ResourceDownload
