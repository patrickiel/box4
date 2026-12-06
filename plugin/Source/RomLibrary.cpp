#include "RomLibrary.h"

namespace RomLibrary
{
	namespace
	{
		constexpr juce::int64 g_maxFileSize = 32 * 1024 * 1024;	// larger files are neither images nor archives of them
		constexpr int g_maxFiles = 5000;

		// what has() last found for each unit's file, so that it is read and hashed again only when it has changed
		struct Seen
		{
			juce::int64 size = -1, modified = 0;
			bool ok = false;
		};
		std::array<Seen, NumUnits> g_seen;
		juce::CriticalSection g_seenLock;

		struct Found
		{
			std::array<bool, NumUnits> added{};
			std::array<bool, NumUnits> already{};
			int unknown64k = 0;

			juce::String summary() const
			{
				juce::StringArray parts;
				for (int u = 0; u < NumUnits; ++u)
				{
					const juce::String n = juce::String(unitId(static_cast<dl4::Product>(u))).toUpperCase();
					if (added[static_cast<size_t>(u)]) parts.add(n + " added");
					else if (already[static_cast<size_t>(u)]) parts.add(n + " already installed");
				}
				if (parts.isEmpty())
					return unknown64k > 0 ? "No supported image: need DL4 1.03, MM4 1.0 or FM4 1.0" : "No EPROM image found";
				return parts.joinIntoString(", ");
			}
		};

		void consider(const void* _data, size_t _size, Found& _found)
		{
			if (_size != 65536)
				return;
			const auto* p = static_cast<const uint8_t*>(_data);
			dl4::Image image;
			if (dl4::identifyImage(std::vector<uint8_t>(p, p + _size), image))
			{
				++_found.unknown64k;
				return;
			}
			const auto u = static_cast<size_t>(image.product);
			// a file that is there but is not this image (a bad dump put into the folder by hand) is replaced
			if (has(image.product))
			{
				if (!_found.added[u])
					_found.already[u] = true;
				return;
			}
			folder().createDirectory();
			if (fileFor(image.product).replaceWithData(_data, _size))
				_found.added[u] = true;
			const juce::ScopedLock sl(g_seenLock);
			g_seen[u] = {};		// a file system with coarse time stamps may show the new file as the old one
		}

		void considerBlock(const juce::MemoryBlock& _data, Found& _found, int _depth);

		void considerZip(const juce::MemoryBlock& _data, Found& _found, int _depth)
		{
			juce::MemoryInputStream in(_data, false);
			juce::ZipFile zip(in);
			for (int i = 0; i < zip.getNumEntries(); ++i)
			{
				const auto* e = zip.getEntry(i);
				if (e == nullptr || e->uncompressedSize > g_maxFileSize || e->filename.endsWithChar('/'))
					continue;
				std::unique_ptr<juce::InputStream> s(zip.createStreamForEntry(i));
				if (!s)
					continue;
				juce::MemoryBlock mb;
				s->readIntoMemoryBlock(mb, g_maxFileSize);
				considerBlock(mb, _found, _depth + 1);
			}
		}

		void considerBlock(const juce::MemoryBlock& _data, Found& _found, const int _depth)
		{
			if (_data.getSize() >= 4 && std::memcmp(_data.getData(), "PK\x03\x04", 4) == 0)
			{
				if (_depth < 3)
					considerZip(_data, _found, _depth);
				return;
			}
			consider(_data.getData(), _data.getSize(), _found);
		}

		void considerFile(const juce::File& _f, Found& _found)
		{
			const auto size = _f.getSize();
			if (size != 65536 && !(size > 4 && size <= g_maxFileSize && _f.hasFileExtension("zip")))
				return;
			juce::MemoryBlock mb;
			if (_f.loadFileAsData(mb))
				considerBlock(mb, _found, 0);
		}
	}

	juce::File folder()
	{
		return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Box4").getChildFile("roms");
	}

	const char* unitId(const dl4::Product _p)
	{
		switch (_p)
		{
		case dl4::Product::MM4: return "mm4";
		case dl4::Product::FM4: return "fm4";
		default: return "dl4";
		}
	}

	juce::File fileFor(const dl4::Product _p)
	{
		return folder().getChildFile(juce::String(unitId(_p)) + ".bin");
	}

	bool load(const dl4::Product _p, dl4::Image& _image)
	{
		// read through juce::File: a path with characters outside the system's code page opens on Windows too
		juce::MemoryBlock data;
		const auto file = fileFor(_p);
		if (file.getSize() != 65536 || !file.loadFileAsData(data))
			return false;
		const auto* p = static_cast<const uint8_t*>(data.getData());
		return !dl4::identifyImage(std::vector<uint8_t>(p, p + data.getSize()), _image) && _image.product == _p;
	}

	bool has(const dl4::Product _p)
	{
		// the editors ask many times a second
		const auto file = fileFor(_p);
		const juce::int64 size = file.existsAsFile() ? file.getSize() : -1;
		const juce::int64 modified = size < 0 ? 0 : file.getLastModificationTime().toMilliseconds();
		const juce::ScopedLock sl(g_seenLock);
		auto& s = g_seen[static_cast<size_t>(_p)];
		if (size != s.size || modified != s.modified)
		{
			dl4::Image image;
			s = {size, modified, size == 65536 && load(_p, image)};
		}
		return s.ok;
	}

	juce::String import(const juce::Array<juce::File>& _items)
	{
		Found found;
		int files = 0;
		for (const auto& item : _items)
		{
			if (item.isDirectory())
			{
				for (const auto& entry : juce::RangedDirectoryIterator(item, true, "*", juce::File::findFiles))
				{
					considerFile(entry.getFile(), found);
					if (++files > g_maxFiles)
						break;
				}
			}
			else
			{
				considerFile(item, found);
			}
		}
		return found.summary();
	}

	juce::String importData(const std::vector<juce::MemoryBlock>& _files)
	{
		Found found;
		for (const auto& data : _files)
			considerBlock(data, found, 0);
		return found.summary();
	}
}
