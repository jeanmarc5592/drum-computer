#include "ProjectMenu.h"

#include <utility>

namespace dc::app
{
    ProjectMenu::ProjectMenu (juce::ApplicationCommandManager& commandManager, const juce::RecentlyOpenedFilesList& recentProjects, std::function<void (const juce::File&)> openRecent)
        : commands (&commandManager), recent (&recentProjects), openRecentProject (std::move (openRecent))
    {
        setApplicationCommandManagerToWatch (commands);
    }

    juce::StringArray ProjectMenu::getMenuBarNames()
    {
        return { "File" };
    }

    juce::PopupMenu ProjectMenu::getMenuForIndex (int, const juce::String&)
    {
        juce::PopupMenu recentMenu;

        for (int index = 0; index < recent->getNumFiles(); ++index)
            recentMenu.addItem (firstRecentItemId + index, recent->getFile (index).getFileNameWithoutExtension());

        juce::PopupMenu menu;
        menu.addCommandItem (commands, newProjectCommand);
        menu.addCommandItem (commands, openProjectCommand);
        menu.addSubMenu ("Open Recent", recentMenu, recentMenu.getNumItems() > 0);
        menu.addSeparator();
        menu.addCommandItem (commands, saveProjectCommand);
        menu.addCommandItem (commands, saveProjectAsCommand);
        return menu;
    }

    void ProjectMenu::menuItemSelected (int menuItemID, int)
    {
        const auto index = menuItemID - firstRecentItemId;

        if (index >= 0 && index < recent->getNumFiles())
            openRecentProject (recent->getFile (index));
    }
} // namespace dc::app
