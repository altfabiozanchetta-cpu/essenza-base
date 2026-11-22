#include "FinestraPlugin.h"
#include "../Finestra.h"

namespace
{
    // La finestra appartiene al PluginWindowState del plugin: il motore la crea e la distrugge.
    class FinestraPlugin : public juce::DocumentWindow
    {
    public:
        explicit FinestraPlugin (te::Plugin& p)
            : DocumentWindow (p.getName(), colori::fondo, DocumentWindow::closeButton), plugin (p)
        {
            setUsingNativeTitleBar (true);
            getConstrainer()->setMinimumOnscreenAmounts (0x10000, 50, 30, 50);

            editor = plugin.createEditor();

            if (editor != nullptr)
            {
                setContentNonOwned (editor.get(), true);
                setBoundsConstrained (getLocalBounds() + plugin.windowState->choosePositionForPluginWindow());
            }

            tracciaPosizione = true;
        }

        ~FinestraPlugin() override
        {
            tracciaPosizione = false;
            plugin.edit.flushPluginStateIfNeeded (plugin);
            clearContentComponent();
            editor.reset();
        }

        bool haEditor() const     { return editor != nullptr; }

        void mostra()
        {
            setVisible (true);
            toFront (false);
        }

    private:
        void closeButtonPressed() override              { plugin.windowState->closeWindowExplicitly(); }

        // I plugin gestiscono da soli la scala dello schermo.
        float getDesktopScaleFactor() const override    { return 1.0f; }

        void moved() override
        {
            if (tracciaPosizione)
                plugin.windowState->lastWindowBounds = getBounds();
        }

        te::Plugin& plugin;
        std::unique_ptr<te::Plugin::EditorComponent> editor;
        bool tracciaPosizione = false;
    };

    class InterfacciaMotore : public te::UIBehaviour
    {
    public:
        std::unique_ptr<juce::Component> createPluginWindow (te::PluginWindowState& stato) override
        {
            auto* s = dynamic_cast<te::Plugin::WindowState*> (&stato);
            if (s == nullptr)
                return {};

            auto finestra = std::make_unique<FinestraPlugin> (s->plugin);
            if (! finestra->haEditor())
                return {};

            finestra->mostra();
            return finestra;
        }
    };

    class ComportamentoMotore : public te::EngineBehaviour
    {
    public:
        bool canScanPluginsOutOfProcess() override    { return true; }
    };
}

std::unique_ptr<te::UIBehaviour> creaInterfacciaMotore()         { return std::make_unique<InterfacciaMotore>(); }
std::unique_ptr<te::EngineBehaviour> creaComportamentoMotore()   { return std::make_unique<ComportamentoMotore>(); }
