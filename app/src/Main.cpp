#include "MainComponent.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>

namespace dc::app
{
    namespace
    {
        // The layout needs this much room (docs/BRAND.md); larger windows get more work area.
        constexpr int minimumWidth = 1280;
        constexpr int minimumHeight = 720;
        constexpr int maximumSize = 16384;
    } // namespace

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name,
                              juce::Desktop::getInstance().getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                              DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            auto* const content = new MainComponent();
            setContentOwned (content, true);
            mainComponent = content;

            // The File menu: in the menu bar on macOS, in the window on Windows (docs/PLAN_M6.md).
#if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (&content->menu());
#else
            setMenuBar (&content->menu());
#endif
            addKeyListener (content->commandManager().getKeyMappings());
            setResizable (true, true);
            setResizeLimits (minimumWidth, minimumHeight, maximumSize, maximumSize);
            centreWithSize (fitToScreen (getWidth(), minimumWidth, true), fitToScreen (getHeight(), minimumHeight, false));
            setVisible (true);
        }

        ~MainWindow() override
        {
#if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (nullptr);
#else
            setMenuBar (nullptr);
#endif
        }

        MainWindow (const MainWindow&) = delete;
        MainWindow& operator= (const MainWindow&) = delete;
        MainWindow (MainWindow&&) = delete;
        MainWindow& operator= (MainWindow&&) = delete;

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

        /** Quits once unsaved changes are saved or let go; the user may cancel. */
        void requestQuit()
        {
            mainComponent->confirmDiscard ([]
                                           { juce::JUCEApplication::quit(); });
        }

    private:
        MainComponent* mainComponent = nullptr; // owned by the window as its content

        /** The content's size, made smaller on a smaller screen, but never below the minimum. */
        static int fitToScreen (int size, int minimum, bool horizontal)
        {
            const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();

            if (display == nullptr)
                return size;

            const auto area = display->userBounds.toNearestInt();
            const auto available = horizontal ? area.getWidth() : area.getHeight();
            return std::max (minimum, std::min (size, available));
        }

        JUCE_LEAK_DETECTOR (MainWindow)
    };

    class DrumComputerApplication : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
        const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
        bool moreThanOneInstanceAllowed() override { return false; }

        void initialise (const juce::String&) override
        {
            mainWindow = std::make_unique<MainWindow> (getApplicationName());
        }

        void shutdown() override
        {
            mainWindow = nullptr;
        }

        void systemRequestedQuit() override
        {
            if (mainWindow != nullptr)
                mainWindow->requestQuit();
            else
                quit();
        }

    private:
        std::unique_ptr<MainWindow> mainWindow;
    };
} // namespace dc::app

START_JUCE_APPLICATION (dc::app::DrumComputerApplication)
