// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2022 TheKodeToad <TheKodeToad@proton.me>
 *  Copyright (c) 2023 Trial97 <alexandru.tripon97@gmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "ModFolderPage.h"
#include "minecraft/mod/Resource.h"
#include "ui/dialogs/ExportToModListDialog.h"
#include "ui/dialogs/InstallLoaderDialog.h"
#include "ui/dialogs/ModConflictsDialog.h"
#include "ui_ExternalResourcesPage.h"

#include <QAbstractItemModel>
#include <QAction>
#include <QActionGroup>
#include <QEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QSortFilterProxyModel>
#include <algorithm>
#include <memory>

#include "Application.h"
#include "Json.h"
#include "QObjectPtr.h"
#include "settings/Setting.h"

#include "ui/dialogs/ChooseProviderDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ResourceDownloadDialog.h"
#include "ui/dialogs/ResourceUpdateDialog.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFilterData.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/ModFolderModel.h"
#include "modplatform/RefreshMetadataTask.h"

#include "tasks/ConcurrentTask.h"
#include "tasks/Task.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {
struct LoaderFilterOption {
    const char* id;
    const char* label;
};

const QList<LoaderFilterOption>& loaderFilterOptions()
{
    static const QList<LoaderFilterOption> options = {
        { "fabric", "Fabric" },
        { "forge", "Forge" },
        { "neoforge", "NeoForge" },
        { "quilt", "Quilt" },
        { "liteloader", "LiteLoader" },
        { "legacy-fabric", "Legacy Fabric" },
        { "ornithe", "Ornithe" },
        { "babric", "Babric" },
        { "bta-babric", "BTA (Babric)" },
        { "rift", "Rift" },
        { "cauldron", "Cauldron" },
    };
    return options;
}
}  // namespace

ModFolderPage::ModFolderPage(MinecraftInstance* inst, ModFolderModel* model, QWidget* parent)
    : ExternalResourcesPage(inst, model, parent), m_model(model)
{
    m_ui->actionDownloadItem->setText(tr("Download Mods"));
    m_ui->actionDownloadItem->setToolTip(tr("Get mods from your local files folder or from online mod platforms"));
    m_ui->actionDownloadItem->setEnabled(true);
    m_ui->actionsToolbar->insertActionBefore(m_ui->actionAddItem, m_ui->actionDownloadItem);

    connect(m_ui->actionDownloadItem, &QAction::triggered, this, &ModFolderPage::downloadMods);

    m_ui->actionUpdateItem->setToolTip(tr("Try to check or update all selected mods (all mods if none are selected)"));
    connect(m_ui->actionUpdateItem, &QAction::triggered, this, [this] { updateMods(); });
    m_ui->actionsToolbar->insertActionBefore(m_ui->actionAddItem, m_ui->actionUpdateItem);

    auto* updateMenu = new QMenu(this);

    auto* update = updateMenu->addAction(tr("Check for Updates"));
    connect(update, &QAction::triggered, this, [this] { updateMods(); });

    auto* updateReleasesOnly = updateMenu->addAction(tr("Check for Updates (Release only)"));
    connect(updateReleasesOnly, &QAction::triggered, this, [this] { updateMods(false, { ModPlatform::IndexedVersionType::Release }); });

    auto* updateIncludeBetas = updateMenu->addAction(tr("Check for Updates (Release and Beta)"));
    connect(updateIncludeBetas, &QAction::triggered, this,
            [this] { updateMods(false, { ModPlatform::IndexedVersionType::Release, ModPlatform::IndexedVersionType::Beta }); });

    auto* updateIncludeAlphas = updateMenu->addAction(tr("Check for Updates (Release, Beta and Alpha)"));
    connect(updateIncludeAlphas, &QAction::triggered, this, [this] {
        updateMods(false, { ModPlatform::IndexedVersionType::Release, ModPlatform::IndexedVersionType::Beta,
                            ModPlatform::IndexedVersionType::Alpha });
    });

    updateMenu->addAction(m_ui->actionVerifyItemDependencies);
    connect(m_ui->actionVerifyItemDependencies, &QAction::triggered, this, [this] { updateMods(true); });

    auto depsDisabled = APPLICATION->settings()->getSetting("ModDependenciesDisabled");
    m_ui->actionVerifyItemDependencies->setVisible(!depsDisabled->get().toBool());
    connect(depsDisabled.get(), &Setting::SettingChanged, this,
            [this](const Setting&, const QVariant& value) { m_ui->actionVerifyItemDependencies->setVisible(!value.toBool()); });

    updateMenu->addSeparator();

    m_actionRefreshMetadata = updateMenu->addAction(tr("Update Metadata"));
    m_actionRefreshMetadata->setToolTip(tr("Look up the selected mods on a mod platform and store their metadata."));
    m_actionRefreshMetadata->setEnabled(!m_model->empty());
    connect(m_actionRefreshMetadata, &QAction::triggered, this, &ModFolderPage::refreshModMetadata);

    updateMenu->addAction(m_ui->actionResetItemMetadata);
    connect(m_ui->actionResetItemMetadata, &QAction::triggered, this, &ModFolderPage::deleteModMetadata);

    m_ui->actionUpdateItem->setMenu(updateMenu);

    m_ui->actionChangeVersion->setToolTip(tr("Change a mod's version."));
    connect(m_ui->actionChangeVersion, &QAction::triggered, this, &ModFolderPage::changeModVersion);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionUpdateItem, m_ui->actionChangeVersion);

    m_ui->actionViewHomepage->setToolTip(tr("View the homepages of all selected mods."));

    m_ui->actionExportMetadata->setToolTip(tr("Export mod's metadata to text."));
    connect(m_ui->actionExportMetadata, &QAction::triggered, this, &ModFolderPage::exportModMetadata);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionViewHomepage, m_ui->actionExportMetadata);

    m_ui->actionsToolbar->insertActionAfter(m_ui->actionViewFolder, m_ui->actionViewConfigs);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionChangeVersion, m_ui->actionLockUpdates);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionLockUpdates, m_ui->actionUnlockUpdates);

    connect(m_ui->actionCheckConflicts, &QAction::triggered, this, &ModFolderPage::checkConflicts);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionUpdateItem, m_ui->actionCheckConflicts);

    setupFilters();
}

bool ModFolderPage::shouldDisplay() const
{
    return true;
}

void ModFolderPage::updateActions()
{
    ExternalResourcesPage::updateActions();

    if (m_actionRefreshMetadata != nullptr) {
        m_actionRefreshMetadata->setEnabled(!m_model->empty());
    }
}

void ModFolderPage::setupFilters()
{
    auto* menu = new QMenu(this);

    menu->addSection(tr("Show"));
    auto* enabledGroup = new QActionGroup(menu);
    enabledGroup->setExclusive(true);

    auto addEnabledFilter = [this, enabledGroup, menu](const QString& text, ResourceFolderModel::ProxyModel::EnabledFilter filter) {
        auto* action = menu->addAction(text);
        action->setCheckable(true);
        enabledGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, filter] {
            static_cast<ResourceFolderModel::ProxyModel*>(m_filterModel)->setEnabledFilter(filter);
        });
        return action;
    };

    auto* allAction = addEnabledFilter(tr("All"), ResourceFolderModel::ProxyModel::EnabledFilter::All);
    addEnabledFilter(tr("Enabled only"), ResourceFolderModel::ProxyModel::EnabledFilter::EnabledOnly);
    addEnabledFilter(tr("Disabled only"), ResourceFolderModel::ProxyModel::EnabledFilter::DisabledOnly);
    allAction->setChecked(true);

    auto* loadersMenu = menu->addMenu(tr("Loaders"));
    for (const auto& option : loaderFilterOptions()) {
        auto* action = loadersMenu->addAction(QString::fromLatin1(option.label));
        action->setCheckable(true);
        action->setData(QString::fromLatin1(option.id));
        m_loaderFilterActions.append(action);
        connect(action, &QAction::triggered, this, [this] { applyLoaderFilter(); });
    }

    menu->addSeparator();
    auto* clearAction = menu->addAction(tr("Clear filters"));
    connect(clearAction, &QAction::triggered, this, [this, allAction] {
        allAction->setChecked(true);
        static_cast<ResourceFolderModel::ProxyModel*>(m_filterModel)->setEnabledFilter(ResourceFolderModel::ProxyModel::EnabledFilter::All);

        for (auto* action : std::as_const(m_loaderFilterActions)) {
            action->setChecked(false);
        }
        applyLoaderFilter();
    });

    m_ui->filterButton->setMenu(menu);
    m_ui->filterButton->setVisible(true);

    const auto icon = QIcon::fromTheme("view-filter");
    if (!icon.isNull()) {
        m_ui->filterButton->setIcon(icon);
        m_ui->filterButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    }
}

void ModFolderPage::applyLoaderFilter()
{
    QStringList loaders;
    for (const auto* action : std::as_const(m_loaderFilterActions)) {
        if (action->isChecked()) {
            loaders.append(action->data().toString());
        }
    }
    static_cast<ResourceFolderModel::ProxyModel*>(m_filterModel)->setLoaderFilter(loaders);
}

void ModFolderPage::updateFrame(const QModelIndex& current, [[maybe_unused]] const QModelIndex& previous)
{
    auto sourceCurrent = m_filterModel->mapToSource(current);
    int row = sourceCurrent.row();
    const Mod& mod = m_model->at(row);
    m_ui->frame->updateWithMod(mod);
}

void ModFolderPage::removeItems(const QItemSelection& selection)
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Delete"),
                                                     tr("If you remove mods while the game is running it may crash your game.\n"
                                                        "Are you sure you want to do this?"),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    auto indexes = selection.indexes();
    auto affected = m_model->getAffectedMods(indexes, EnableAction::DISABLE);
    if (!affected.isEmpty()) {
        auto* box = CustomMessageBox::selectable(this, tr("Confirm Disable"),
                                                 tr("The mods you are trying to delete are required by %1 mods.\n"
                                                    "Do you want to disable them?")
                                                     .arg(affected.length()),
                                                 QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
                                                 QMessageBox::Cancel);
        QString details = tr("The following mods depend on the mod(s) you want to remove:");
        for (auto indx : affected) {
            const Mod& mod = m_model->at(indx.row());
            details += QString("\n- %1 (%2)").arg(mod.name(), mod.internalId());
        }
        box->setDetailedText(details);
        const auto response = box->exec();

        if (response == QMessageBox::Cancel) {
            return;
        }
        if (response == QMessageBox::Yes) {
            m_model->setResourceEnabled(affected, EnableAction::DISABLE);
        }
    }
    m_model->deleteResources(indexes);
}

void ModFolderPage::downloadMods()
{
    auto* profile = m_instance->getPackProfile();
    if (!profile->getModLoaders().has_value() && handleNoModLoader()) {
        return;
    }

    m_downloadDialog = ResourceDownload::ResourceDownloadDialog::createMod(this, m_model, m_instance);
    connect(this, &QObject::destroyed, m_downloadDialog, &QDialog::close);
    connect(m_downloadDialog, &QDialog::finished, this, &ModFolderPage::downloadDialogFinished);

    m_downloadDialog->open();
}

void ModFolderPage::downloadDialogFinished(int result)
{
    if (result != 0) {
        ConcurrentTask tasks(tr("Download Mods"), APPLICATION->settings()->get("NumberOfConcurrentDownloads").toInt());
        connect(&tasks, &Task::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
        connect(&tasks, &Task::succeeded, this, [this, &tasks]() {
            QStringList warnings = tasks.warnings();
            if (warnings.count()) {
                CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
            }
        });

        if (m_downloadDialog) {
            for (auto& task : m_downloadDialog->getTasks()) {
                tasks.addTask(task);
            }
        } else {
            qWarning() << "ResourceDownloadDialog vanished before we could collect tasks!";
        }

        ProgressDialog loadDialog(this);
        loadDialog.showSkipButton();
        loadDialog.execWithTask(&tasks);

        m_model->update();
    }
    if (m_downloadDialog) {
        m_downloadDialog->deleteLater();
    }
}

void ModFolderPage::updateMods(bool includeDeps, std::vector<ModPlatform::IndexedVersionType> releaseTypes)
{
    auto* profile = m_instance->getPackProfile();
    if (!profile->getModLoaders().has_value() && handleNoModLoader()) {
        return;
    }
    if (APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
        QMessageBox::critical(this, tr("Error"), tr("Mod updates are unavailable when metadata is disabled!"));
        return;
    }

    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response =
            CustomMessageBox::selectable(this, tr("Confirm Update"),
                                         tr("Updating mods while the game is running may cause mod duplication and game crashes.\n"
                                            "The old files may not be deleted as they are in use.\n"
                                            "Are you sure you want to do this?"),
                                         QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();

    auto modsList = m_model->selectedResources(selection);
    bool useAll = modsList.empty();
    if (useAll) {
        modsList = m_model->allResources();
    }

    ResourceUpdateDialog updateDialog(this, m_instance, m_model, modsList, includeDeps, profile->getModLoadersList(), std::move(releaseTypes));
    updateDialog.checkCandidates();

    if (updateDialog.aborted()) {
        return;
    }
    if (updateDialog.noUpdates()) {
        QString message{ tr("'%1' is up-to-date! :)").arg(modsList.front()->name()) };
        if (modsList.size() > 1) {
            if (useAll) {
                message = tr("All mods are up-to-date! :)");
            } else {
                message = tr("All selected mods are up-to-date! :)");
            }
        }
        CustomMessageBox::selectable(this, tr("Update checker"), message)->exec();
        return;
    }

    if (updateDialog.exec() != 0) {
        ConcurrentTask tasks("Download Mods", APPLICATION->settings()->get("NumberOfConcurrentDownloads").toInt());
        connect(&tasks, &Task::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
        connect(&tasks, &Task::succeeded, this, [this, &tasks]() {
            QStringList warnings = tasks.warnings();
            if (warnings.count()) {
                CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
            }
        });

        for (const auto& task : updateDialog.getTasks()) {
            tasks.addTask(task);
        }

        ProgressDialog loadDialog(this);
        loadDialog.showSkipButton();
        loadDialog.execWithTask(&tasks);

        m_model->update();
    }
}

void ModFolderPage::refreshModMetadata()
{
    auto* profile = m_instance->getPackProfile();
    if (!profile->getModLoaders().has_value() && handleNoModLoader()) {
        return;
    }
    if (APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
        QMessageBox::critical(this, tr("Error"), tr("Mod updates are unavailable when metadata is disabled!"));
        return;
    }

    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto modsList = m_model->selectedMods(selection);
    const bool allMods = modsList.isEmpty();
    if (allMods) {
        modsList = m_model->allMods();
    }

    // Folders are mods too as far as the model is concerned, but a platform cannot know them.
    modsList.erase(std::remove_if(modsList.begin(), modsList.end(),
                                  [](const Mod* mod) { return mod->type() == ResourceType::FOLDER; }),
                   modsList.end());
    if (modsList.isEmpty()) {
        return;
    }

    ChooseProviderDialog chooser(this, true, false);
    chooser.setDescription(
        allMods ? tr("Choose where to look for metadata for every mod in the folder. If a mod is not found in the chosen platform, the "
                     "other one can be tried automatically.")
                : tr("Choose where to look for metadata for the selected mods. If a mod is not found in the chosen platform, the other "
                     "one can be tried automatically."));
    if (chooser.exec() != QDialog::Accepted) {
        return;
    }

    auto response = chooser.getResponse();

    QList<Resource*> resources;
    resources.reserve(modsList.size());
    for (auto* mod : modsList) {
        resources.append(mod);
    }

    auto task = makeShared<RefreshMetadataTask>(resources, m_model->indexDir(), response.chosen, response.try_others);

    ProgressDialog loadDialog(this);
    loadDialog.showSkipButton();
    loadDialog.setWindowTitle(tr("Updating metadata..."));
    const auto result = loadDialog.execWithTask(task.get());

    // Some metadata may have been written before the user aborted, so refresh the listing either way.
    m_model->update();

    if (result != QDialog::Accepted) {
        return;
    }

    const auto& failed = task->failed();
    if (failed.isEmpty()) {
        CustomMessageBox::selectable(this, tr("Metadata update"), tr("Metadata updated."), QMessageBox::Information)->exec();
        return;
    }

    QStringList failedNames;
    failedNames.reserve(failed.size());
    for (auto* resource : failed) {
        failedNames.append(resource->fileinfo().fileName());
    }

    auto* box = CustomMessageBox::selectable(this, tr("Metadata update"),
                                             tr("Could not find metadata for the selected mods:"), QMessageBox::Warning);
    box->setDetailedText(failedNames.join('\n'));
    box->exec();
}

void ModFolderPage::deleteModMetadata()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto selectionCount = m_model->selectedMods(selection).length();
    if (selectionCount == 0) {
        return;
    }
    if (selectionCount > 1) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Removal"),
                                                     tr("You are about to remove the metadata for %1 mods.\n"
                                                        "Are you sure?")
                                                         .arg(selectionCount),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    m_model->deleteMetadata(selection);
}

void ModFolderPage::changeModVersion()
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(
                            this, tr("Confirm Change Version"),
                            tr("Changing version of mods while the game is running may cause mod duplication and game crashes.\n"
                               "The old files may not be deleted as they are in use.\n"
                               "Are you sure you want to do this?"),
                            QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    auto* profile = m_instance->getPackProfile();
    if (!profile->getModLoaders().has_value() && handleNoModLoader()) {
        return;
    }
    if (APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
        QMessageBox::critical(this, tr("Error"), tr("Mod updates are unavailable when metadata is disabled!"));
        return;
    }
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto modsList = m_model->selectedMods(selection);
    if (modsList.length() != 1 || modsList[0]->metadata() == nullptr) {
        return;
    }

    m_downloadDialog = ResourceDownload::ResourceDownloadDialog::createMod(this, m_model, m_instance, true);
    connect(this, &QObject::destroyed, m_downloadDialog, &QDialog::close);
    connect(m_downloadDialog, &QDialog::finished, this, &ModFolderPage::downloadDialogFinished);

    m_downloadDialog->setResourceMetadata((*modsList.begin())->metadata());
    m_downloadDialog->open();
}

void ModFolderPage::exportModMetadata()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto selectedMods = m_model->selectedMods(selection);
    if (selectedMods.length() == 0) {
        selectedMods = m_model->allMods();
    }

    std::ranges::sort(selectedMods, [](const Mod* a, const Mod* b) { return a->name() < b->name(); });
    ExportToModListDialog dlg(m_instance->name(), selectedMods, this);
    dlg.exec();
}

void ModFolderPage::checkConflicts()
{
    auto* dialog = new ModConflictsDialog(static_cast<MinecraftInstance*>(m_instance), m_model, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

CoreModFolderPage::CoreModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent) : ModFolderPage(inst, mods, parent)
{
    auto* version = inst->getPackProfile();
    if ((version != nullptr) && version->getComponent("net.minecraftforge") && version->getComponent("net.minecraft")) {
        auto minecraftCmp = version->getComponent("net.minecraft");
        if (!minecraftCmp->m_loaded) {
            if (auto res = version->reload(Net::Mode::Offline); !res) {
                qWarning() << "Failed to reload components:" << res.error();
            }
            auto update = version->getCurrentTask();
            if (update) {
                connect(update.get(), &Task::finished, this, [this] {
                    if (m_container) {
                        m_container->refreshContainer();
                    }
                });
                if (!update->isRunning()) {
                    update->start();
                }
            }
        }
    }
}

bool CoreModFolderPage::shouldDisplay() const
{
    if (ModFolderPage::shouldDisplay()) {
        auto* version = m_instance->getPackProfile();
        if ((version == nullptr) || !version->getComponent("net.minecraftforge") || !version->getComponent("net.minecraft")) {
            return false;
        }
        auto minecraftCmp = version->getComponent("net.minecraft");
        return minecraftCmp->m_loaded && minecraftCmp->getReleaseDateTime() < g_VersionFilterData.legacyCutoffDate;
    }
    return false;
}

NilModFolderPage::NilModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent) : ModFolderPage(inst, mods, parent) {}

bool NilModFolderPage::shouldDisplay() const
{
    return m_model->dir().exists();
}

// Helper function so this doesn't need to be duplicated 3 times
inline bool ModFolderPage::handleNoModLoader()
{
    int resp = QMessageBox::question(
        this, ModFolderPage::tr("Missing Mod Loader"),
        ModFolderPage::tr("You need to install a compatible mod loader before installing mods. Would you like to do so?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (resp == QMessageBox::Yes) {
        // Should be safe
        auto* profile = this->m_instance->getPackProfile();
        InstallLoaderDialog dialog(profile, QString(), this);
        // true if the user went through the install loader dialog
        // false if the dialog got canceled/closed
        bool dialogAccepted = dialog.exec() != 0;
        this->m_container->refreshContainer();

        if (!dialogAccepted) {
            return true;
        }
        if (!profile->getModLoaders().has_value()) {
            CustomMessageBox::selectable(this, tr("Error"), tr("No mod loader was installed. Please try again."), QMessageBox::Warning)
                ->show();
            return true;
        }
        return false;
    }
    // Nothing happens the dialog is already closing
    // returning true so the caller doesn't go and continue with opening it's dialog without a mod loader
    return true;
}
