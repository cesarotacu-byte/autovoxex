#pragma once

#include "PluginProcessor.h"

class EditorContent;

// Ventana del plugin: contiene un panel de diseño fijo (1000 x 640) que se escala
// proporcionalmente cuando el usuario cambia el tamaño de la ventana.
class AutoVoxExEditor : public juce::AudioProcessorEditor
{
public:
    explicit AutoVoxExEditor (AutoVoxExProcessor&);
    ~AutoVoxExEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<EditorContent> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoVoxExEditor)
};
