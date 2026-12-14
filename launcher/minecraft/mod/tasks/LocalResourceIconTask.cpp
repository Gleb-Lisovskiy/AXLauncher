// SPDX-License-Identifier: GPL-3.0-only

#include "LocalResourceIconTask.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>

#include "Application.h"
#include "FileSystem.h"
#include "net/ApiRequest.h"
#include "net/NetJob.h"

LocalResourceIconTask::LocalResourceIconTask(QUrl logoUrl, QString destinationPath, QObject* parent)
    : Task(false), m_logoUrl(std::move(logoUrl)), m_destination(std::move(destinationPath))
{
    setAbortable(true);
}

bool LocalResourceIconTask::abort()
{
    m_aborted = true;
    if (auto* job = m_job.load()) {
        job->abort();
        return true;
    }
    return false;
}

void LocalResourceIconTask::executeTask()
{
    if (m_logoUrl.isEmpty() || m_destination.isEmpty() || QFileInfo::exists(m_destination)) {
        emitSucceeded();
        return;
    }

    FS::ensureFilePathExists(m_destination);

    auto* job = new NetJob(tr("Resource icon"), APPLICATION->network(), 1);
    job->setAskRetry(false);
    job->addNetAction(Net::ApiRequest::makeFile(m_logoUrl, m_destination));
    m_job = job;

    auto finish = [this, job](bool succeeded) {
        m_job = nullptr;
        job->deleteLater();

        if (m_aborted) {
            emitAborted();
            return;
        }

        if (!succeeded) {
            qWarning() << "Could not download the resource icon" << m_logoUrl << "- keeping the resource without it";
            QFile::remove(m_destination);
        }

        // An icon is a nicety; it must never fail the install it belongs to.
        emitSucceeded();
    };

    connect(job, &Task::succeeded, this, [finish] { finish(true); });
    connect(job, &Task::failed, this, [finish](const QString& reason) {
        qWarning() << "Could not download a resource icon:" << reason;
        finish(false);
    });
    connect(job, &Task::aborted, this, [finish] { finish(false); });

    job->start();
}
