// SPDX-FileCopyrightText: 2026 Kerilom <89039577+Gleb-Lisovskiy@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#include "ForkTranslations.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include "Application.h"
#include "BuildConfig.h"
#include "FileSystem.h"
#include "POTranslator.h"

ForkTranslations::ForkTranslations() = default;
ForkTranslations::~ForkTranslations() = default;

QStringList ForkTranslations::searchPaths() const
{
    const QString appDir = QCoreApplication::applicationDirPath();
    return { FS::PathCombine(appDir, "translations"),
             FS::PathCombine(appDir, "share", "translations"),
             // System-wide installs put the catalog next to the jars and other
             // runtime data (e.g. /usr/share/PrismLauncher/translations), not
             // next to the binary.
             FS::PathCombine(APPLICATION->root(), "share", BuildConfig.LAUNCHER_NAME, "translations"),
             FS::PathCombine(APPLICATION->dataRoot(), "translations") };
}

void ForkTranslations::load(const QString& language)
{
    // Whatever was loaded before goes first, so switching back and forth does not stack translators.
    m_translator.reset();

    if (language.isEmpty() || language == "en") {
        return;  // English is the source language; there is nothing to translate from.
    }

    for (const auto& dir : searchPaths()) {
        const auto path = FS::PathCombine(dir, "fork_" + language + ".po");
        if (!QFileInfo::exists(path)) {
            continue;
        }

        auto translator = std::make_unique<POTranslator>(path);
        if (translator->isEmpty()) {
            qWarning() << "Fork translation catalog is unreadable:" << path;
            continue;
        }

        // Installed after the server's translator, so it is consulted first.
        if (!QCoreApplication::installTranslator(translator.get())) {
            qWarning() << "Failed to install fork translation catalog:" << path;
            continue;
        }

        qDebug() << "Loaded fork translation catalog for" << language << "from" << path;
        m_translator = std::move(translator);
        return;
    }

    qDebug() << "No fork translation catalog for" << language;
}