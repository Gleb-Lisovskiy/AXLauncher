#pragma once

#include "ModIndex.h"

#include "modplatform/helpers/HashUtils.h"

#include <QDir>
#include <QUrl>

#include "minecraft/mod/Resource.h"

class EnsureMetadataTask : public Task {
    Q_OBJECT

   public:
    EnsureMetadataTask(Resource*, const QDir&, ModPlatform::ResourceProvider = ModPlatform::ResourceProvider::MODRINTH);
    EnsureMetadataTask(QList<Resource*>&, const QDir&, ModPlatform::ResourceProvider = ModPlatform::ResourceProvider::MODRINTH);
    EnsureMetadataTask(QHash<QString, Resource*>&, const QDir&, ModPlatform::ResourceProvider = ModPlatform::ResourceProvider::MODRINTH);

    ~EnsureMetadataTask() override = default;

    Task::Ptr getHashingTask() { return m_hashingTask; }
    void setUpdateLock(bool lockUpdate) { m_lockUpdate = lockUpdate; }
    /** Look the resource up even when it already has metadata from this provider, so that a
     *  metadata refresh picks up changes made on the platform since it was first installed. */
    void setForceUpdate(bool forceUpdate) { m_forceUpdate = forceUpdate; }
    /** The logo the platform showed for a resource this task looked up, or an empty URL when the
     *  platform did not provide one. The caller can store it as a fallback for a jar without an
     *  icon of its own. */
    auto iconUrl(Resource* resource) const -> QUrl { return m_iconUrls.value(resource); }

   public slots:
    bool abort() override;
   protected slots:
    void executeTask() override;

   private:
    // FIXME: Move to their own namespace
    Task::Ptr modrinthVersionsTask();
    Task::Ptr modrinthProjectsTask();

    Task::Ptr flameVersionsTask();
    Task::Ptr flameProjectsTask();

    // Helpers
    enum class RemoveFromList : std::uint8_t { Yes, No };
    void emitReady(Resource*, QString key = {}, RemoveFromList = RemoveFromList::Yes);
    void emitFail(Resource*, QString key = {}, RemoveFromList = RemoveFromList::Yes);

    // Hashes and stuff
    Hashing::Hasher::Ptr createNewHash(Resource*);
    QString getExistingHash(Resource*);

   private slots:
    void updateMetadata(ModPlatform::IndexedPack& pack, ModPlatform::IndexedVersion& ver, Resource*);
    void updateMetadataCallback(ModPlatform::IndexedPack& pack, Resource* resource);

   signals:
    void metadataReady(Resource*);
    void metadataFailed(Resource*);

   private:
    QHash<QString, Resource*> m_resources;
    QDir m_indexDir;
    ModPlatform::ResourceProvider m_provider;

    QHash<QString, ModPlatform::IndexedVersion> m_tempVersions;
    QHash<Resource*, QUrl> m_iconUrls;
    Task::Ptr m_hashingTask;
    Task::Ptr m_currentTask;
    QHash<QString, Task::Ptr> m_updateMetadataTasks;
    bool m_lockUpdate = false;
    bool m_forceUpdate = false;
};
