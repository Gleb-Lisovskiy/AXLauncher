// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDir>
#include <QList>

#include "modplatform/ModIndex.h"
#include "tasks/Task.h"

class Resource;

/** Re-resolves the platform metadata of a set of installed resources.
 *
 *  A mod that was copied into an instance by hand has no metadata, so the launcher cannot check it
 *  for updates or tell what it is. The same is true of metadata that has gone stale after a project
 *  moved between platforms. This looks the resources up again, optionally falling back to the other
 *  provider when the chosen one does not know a particular file.
 *
 *  A resource that neither provider knows is not an error for the whole run: the rest can still be
 *  refreshed, and the caller is told which ones were left alone.
 */
class RefreshMetadataTask : public Task {
    Q_OBJECT
   public:
    RefreshMetadataTask(QList<Resource*> resources,
                        QDir indexDir,
                        ModPlatform::ResourceProvider primary,
                        bool tryOtherProvider);

    void executeTask() override;
    bool abort() override;

    auto updated() const -> const QList<Resource*>& { return m_updated; }
    auto failed() const -> const QList<Resource*>& { return m_failed; }

   private:
    /** Take the pass's resources by value: the fallback pass hands over failed(), which a
     *  reference would see cleared once startPass begins the new pass. */
    void startPass(ModPlatform::ResourceProvider provider, QList<Resource*> resources);
    void finishPass();
    /** Fetch the platform logos of the refreshed mods whose jars carry no icon. */
    void startIconPhase();
    void finishIcons();

    QList<Resource*> m_resources;
    QDir m_indexDir;
    ModPlatform::ResourceProvider m_primary;
    bool m_tryOtherProvider = false;

    QList<Resource*> m_passResources;
    QList<Resource*> m_passUpdated;
    QList<Resource*> m_passFailed;

    QList<Resource*> m_updated;
    QList<Resource*> m_failed;
    QHash<Resource*, QUrl> m_iconUrls;

    Task::Ptr m_current;
    /** Kept alive until this task is destroyed so a pass is not deleted while it emits finished(). */
    QList<Task::Ptr> m_finishedTasks;

    bool m_secondPass = false;
    bool m_aborted = false;
};
