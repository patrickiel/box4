#pragma once
// The user's own EPROM images, identified by SHA-256 and kept in a private folder of this computer
// (~/.config/Box4/roms on Linux), so that they are found again by every instance and session.
// Nothing here downloads or ships firmware.

#include <vector>

#include <juce_core/juce_core.h>

#include "machine.h"

namespace RomLibrary
{
	constexpr int NumUnits = 3;

	juce::File folder();
	juce::File fileFor(dl4::Product _p);
	bool has(dl4::Product _p);					// the file is there and is that unit's image
	bool load(dl4::Product _p, dl4::Image& _image);	// false when it is missing or not that unit's image
	const char* unitId(dl4::Product _p);		// "dl4", "mm4", "fm4"

	// files, folders (searched recursively) and .zip archives; any 64 KB file whose hash matches a supported
	// image is copied into the library. Returns what was found, for the UI
	juce::String import(const juce::Array<juce::File>& _items);
	juce::String importData(const std::vector<juce::MemoryBlock>& _files);	// the contents of files, as one import
}
