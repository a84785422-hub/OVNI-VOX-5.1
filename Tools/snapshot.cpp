// Capture de l'interface sans fenetre : ovni_snapshot out.png [scale] [beat 0/1] [predrop 0/1]
#include "../Source/JuceIncludes.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    ovni::OvniVoxProcessor proc;
    proc.prepareToPlay (44100.0, 512);
    if (argc > 4 && atoi (argv[4]) == 1) proc.apvts.getParameter (ovni::ID::vocalMode)->setValueNotifyingHost (1.0f);
    proc.apvts.getParameter (ovni::ID::syncHost)->setValueNotifyingHost (0.0f);
    juce::Thread::sleep (200);
    for (int i = 0; i < 1500; ++i)
    {
        proc.pollFromMessageThread(); juce::MessageManager::getInstance()->runDispatchLoopUntil (5); juce::Thread::sleep (20);
        auto v = proc.getVocal();
        if (v != nullptr && ! v->preview && ! proc.generating.load() && i > 20) break;
    }
    proc.applyPreset (1);
    if (argc > 3 && atoi (argv[3]) == 1) proc.apvts.getParameter (ovni::ID::mode)->setValueNotifyingHost (1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const float s = argc > 2 ? (float) atof (argv[2]) : 1.0f;
    ed->setSize ((int) (ovni::kBaseW * s), (int) (ovni::kBaseH * s));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (argc > 1 ? argv[1] : "snap.png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
