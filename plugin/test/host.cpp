// Loads the installed VST3 the way a JUCE host (Plectrify) does: scan, instantiate, process, open the editor.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

int main(int argc, char** argv)
{
	juce::ScopedJuceInitialiser_GUI gui;
	juce::VST3PluginFormat fmt;
	juce::OwnedArray<juce::PluginDescription> found;
	fmt.findAllTypesForFile(found, argv[1]);
	std::printf("scan: %d plugin(s)\n", found.size());
	if (found.isEmpty()) return 1;
	const auto& d = *found[0];
	std::printf("  %s by %s, category %s, %d in / %d out\n", d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(), d.category.toRawUTF8(), d.numInputChannels, d.numOutputChannels);
	juce::String err;
	auto inst = fmt.createInstanceFromDescription(d, 48000.0, 256, err);
	if (!inst) { std::printf("instantiate failed: %s\n", err.toRawUTF8()); return 1; }
	inst->prepareToPlay(48000.0, 256);
	juce::AudioBuffer<float> buf(2, 256); juce::MidiBuffer midi;
	double e = 0;
	for (int b = 0; b < 48000 * 3 / 256; ++b)
	{
		for (int i = 0; i < 256; ++i) { const float v = 0.2f * std::sin(0.05f * (b * 256 + i)); buf.setSample(0, i, v); buf.setSample(1, i, v); }
		inst->processBlock(buf, midi);
		for (int i = 0; i < 256; ++i) e += buf.getSample(0, i) * buf.getSample(0, i);
	}
	std::printf("processed 3 s, out rms %.4f, %d parameters, latency %d\n", std::sqrt(e / (48000 * 3)), inst->getParameters().size(), inst->getLatencySamples());
	std::unique_ptr<juce::AudioProcessorEditor> ed(inst->createEditorIfNeeded());
	std::printf("editor: %s %dx%d\n", ed ? "ok" : "none", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
	ed.reset();
	inst->releaseResources();
	inst.reset();
	std::printf("unloaded\n");
	return 0;
}
