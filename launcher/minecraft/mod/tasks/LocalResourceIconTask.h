// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>
#include <QUrl>

#include <atomic>

#include "tasks/Task.h"

class NetJob;

/** Downloads the icon a resource platform shows for a downloaded resource.
 *
 *  Mods usually carry their icon inside the jar, but a fair number do not. Their platform page
 *  still has a logo, and that is what the launcher's download list already displays. Saving it
 *  next to the resource metadata lets the installed resource keep an icon too.
 *
 *  The download is deliberately unable to fail the surrounding install: a missing icon is a
 *  cosmetic problem, not a reason to throw away a mod that downloaded correctly.
 */
class LocalResourceIconTask : public Task {
    Q_OBJECT
   public:
    LocalResourceIconTask(QUrl logoUrl, QString destinationPath, QObject* parent = nullptr);

    void executeTask() override;
    bool abort() override;

   private:
    QUrl m_logoUrl;
    QString m_destination;
    /** Set from abort(), which may run on a different thread than the download. */
    std::atomic_bool m_aborted = false;
    std::atomic<NetJob*> m_job = nullptr;
};
