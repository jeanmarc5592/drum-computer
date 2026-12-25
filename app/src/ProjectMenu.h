#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace dc::app
{
    /** The command ids of the File menu (docs/PLAN_M6.md, "Projects"). */
    inline constexpr juce::CommandID newProjectCommand = 0x2001;
    inline constexpr juce::CommandID openProjectCommand = 0x2002;
    inline constexpr juce::CommandID saveProjectCommand = 0x2003;
    inline constexpr juce::CommandID saveProjectAsCommand = 0x2004;

    /** The File menu: New, Open…, Open Recent, Save and Save As… The commands themselves, with
        their shortcuts, come from the command manager; choosing a recent project calls back. */
    class ProjectMenu : public juce::MenuBarModel
    {
    public:
        static constexpr int maxRecentProjects = 10;

        ProjectMenu (juce::ApplicationCommandManager& commandManager, const juce::RecentlyOpenedFilesList& recentProjects, std::function<void (const juce::File&)> openRecent);
        ~ProjectMenu() override = default;

        ProjectMenu (const ProjectMenu&) = delete;
        ProjectMenu& operator= (const ProjectMenu&) = delete;
        ProjectMenu (ProjectMenu&&) = delete;
        ProjectMenu& operator= (ProjectMenu&&) = delete;

        juce::StringArray getMenuBarNames() override;
        juce::PopupMenu getMenuForIndex (int topLevelMenuIndex, const juce::String& menuName) override;
        void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

    private:
        static constexpr int firstRecentItemId = 0x3001;

        juce::ApplicationCommandManager* commands;
        const juce::RecentlyOpenedFilesList* recent;
        std::function<void (const juce::File&)> openRecentProject;
    };
} // namespace dc::app
