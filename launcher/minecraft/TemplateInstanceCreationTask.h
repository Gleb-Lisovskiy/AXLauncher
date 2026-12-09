// SPDX-FileCopyrightText: 2026 Kerilom <89039577+Gleb-Lisovskiy@users.noreply.github.com>
//
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <memory>

#include "InstanceTask.h"
#include "InstanceTemplate.h"
#include "minecraft/MinecraftInstance.h"

/** Creates a new instance from a saved template.
 *
 *  This is the counterpart of saving one: the recorded components are set up from scratch, the
 *  recorded settings are written to the fresh instance.cfg, and the content files the template
 *  carries are copied out of the template's own folder and into the matching folders of the new
 *  instance. */
class TemplateCreationTask final : public InstanceTask {
    Q_OBJECT
   public:
    explicit TemplateCreationTask(InstanceTemplate tpl);

    void executeTask() override;

   private:
    std::unique_ptr<MinecraftInstance> createInstance();
    void copyTemplateFiles(MinecraftInstance& instance);

    InstanceTemplate m_template;
    std::unique_ptr<MinecraftInstance> m_instance;
    QString m_error;
};
