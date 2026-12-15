// SPDX-License-Identifier: GPL-3.0-only

#include "RefreshMetadataTask.h"

#include <QDebug>
#include <QHash>
#include <QUrl>
#include <utility>

#include "QObjectPtr.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/Resource.h"
#include "minecraft/mod/tasks/LocalResourceIconTask.h"
#include "modplatform/EnsureMetadataTask.h"
#include "tasks/SequentialTask.h"

namespace {
ModPlatform::ResourceProvider otherProvider(ModPlatform::ResourceProvider provider)
{
    return provider == ModPlatform::ResourceProvider::MODRINTH ? ModPlatform::ResourceProvider::FLAME
                                                               : ModPlatform::ResourceProvider::MODRINTH;
}

void appendUnique(QList<Resource*>& list, Resource* resource)
{
    if (resource != nullptr && !list.contains(resource)) {
        list.append(resource);
    }
}
}  // namespace

RefreshMetadataTask::RefreshMetadataTask(QList<Resource*> resources,
                                         QDir indexDir,
                                         ModPlatform::ResourceProvider primary,
                                         bool tryOtherProvider)
    : m_resources(std::move(resources))
    , m_indexDir(std::move(indexDir))
    , m_primary(primary)
    , m_tryOtherProvider(tryOtherProvider)
{
    setAbortable(true);
}

void RefreshMetadataTask::executeTask()
{
    setStatus(tr("Updating metadata..."));

    if (m_resources.isEmpty()) {
        emitSucceeded();
        return;
    }

    m_secondPass = false;
    startPass(m_primary, m_resources);
}

bool RefreshMetadataTask::abort()
{
    if (m_aborted) {
        return true;
    }

    m_aborted = true;
    if (m_current != nullptr) {
        m_current->abort();
    } else if (isRunning()) {
        emitAborted();
    }
    return true;
}

void RefreshMetadataTask::startPass(ModPlatform::ResourceProvider provider, QList<Resource*> resources)
{
    m_passResources = std::move(resources);
    m_passUpdated.clear();
    m_passFailed.clear();

    auto metadataTask = makeShared<EnsureMetadataTask>(m_passResources, m_indexDir, provider);
    metadataTask->setForceUpdate(true);

    connect(metadataTask.get(), &EnsureMetadataTask::metadataReady, this,
            [this, metadataTask](Resource* resource) {
                appendUnique(m_passUpdated, resource);
                const auto logo = metadataTask->iconUrl(resource);
                if (!logo.isEmpty()) {
                    m_iconUrls.insert(resource, logo);
                }
            });
    connect(metadataTask.get(), &EnsureMetadataTask::metadataFailed, this,
            [this](Resource* resource) { appendUnique(m_passFailed, resource); });

    auto pass = makeShared<SequentialTask>(tr("Updating metadata..."));
    if (auto hashingTask = metadataTask->getHashingTask(); hashingTask != nullptr) {
        pass->addTask(hashingTask);
    }
    pass->addTask(metadataTask);

    connect(pass.get(), &Task::finished, this,
            [this] { QMetaObject::invokeMethod(this, &RefreshMetadataTask::finishPass, Qt::QueuedConnection); });

    m_current = pass;
    propagateFromOther(pass.get());
    pass->start();
}

void RefreshMetadataTask::finishPass()
{
    if (m_current != nullptr) {
        m_finishedTasks.append(m_current);
        m_current.reset();
    }

    if (m_aborted) {
        if (isRunning()) {
            emitAborted();
        }
        return;
    }

    // Some failures, such as the whole request failing, do not produce a per-resource signal. Treat
    // anything the pass neither refreshed nor explicitly rejected as unresolved so the fallback
    // provider still gets a chance at it.
    for (auto* resource : std::as_const(m_passResources)) {
        if (!m_passUpdated.contains(resource) && !m_passFailed.contains(resource)) {
            m_passFailed.append(resource);
        }
    }

    for (auto* resource : std::as_const(m_passUpdated)) {
        appendUnique(m_updated, resource);
    }

    if (!m_secondPass && m_tryOtherProvider && !m_passFailed.isEmpty()) {
        m_secondPass = true;
        startPass(otherProvider(m_primary), m_passFailed);
        return;
    }

    m_failed = m_passFailed;
    startIconPhase();
}

void RefreshMetadataTask::startIconPhase()
{
    auto icons = makeShared<SequentialTask>(tr("Downloading mod icons..."));
    int iconCount = 0;
    for (auto* resource : std::as_const(m_updated)) {
        // Only mods get a platform logo, and a jar that really carries the icon it names does not
        // need one. Checking iconPath() alone is wrong: mods often name a logoFile they never ship.
        auto* mod = dynamic_cast<Mod*>(resource);
        if (mod == nullptr || mod->hasEmbeddedIcon()) {
            continue;
        }

        const auto logo = m_iconUrls.value(resource);
        const auto destination = mod->platformIconPath();
        if (logo.isEmpty() || destination.isEmpty()) {
            continue;
        }

        icons->addTask(makeShared<LocalResourceIconTask>(logo, destination));
        iconCount++;
    }

    if (iconCount == 0) {
        if (m_aborted) {
            if (isRunning()) {
                emitAborted();
            }
        } else {
            emitSucceeded();
        }
        return;
    }

    setStatus(tr("Downloading mod icons..."));
    connect(icons.get(), &Task::finished, this,
            [this] { QMetaObject::invokeMethod(this, &RefreshMetadataTask::finishIcons, Qt::QueuedConnection); });

    m_current = icons;
    icons->start();
}

void RefreshMetadataTask::finishIcons()
{
    if (m_current != nullptr) {
        m_finishedTasks.append(m_current);
        m_current.reset();
    }

    if (m_aborted) {
        if (isRunning()) {
            emitAborted();
        }
    } else {
        emitSucceeded();
    }
}
