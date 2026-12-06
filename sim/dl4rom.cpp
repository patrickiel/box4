#include "dl4rom.h"

#include <fstream>
#include <iterator>

#include "sha256.h"

namespace dl4
{
	namespace
	{
		constexpr const char* g_hashDL4_103 = "821eac30cd04b05d3a76b717f95bbb8f06892deb25b7aec285296ce27872ab07";

		constexpr uint32_t g_mainPtr = 0x5C01;
		constexpr uint32_t g_mainCount = 0x421;
		constexpr uint32_t g_overlayTable = 0x818D;	// 16 x {count, ptr}
		constexpr uint32_t g_paramArrays = 0x5B35;	// 6 x 16 x ptr, array k = knob k, array 0 = constants
		constexpr uint32_t g_switchTable = 0x8C0E;	// 16 x u16, rotary code → model
		constexpr uint32_t g_algoTable = 0x4B14;	// 16 x u8, model → DSP algorithm
	}

	Word Curve::eval(const uint8_t _knob) const
	{
		const uint32_t idx = _knob >> 3;
		const uint32_t frac = _knob & 7;

		if (frac == 0)
			return points[idx];
		if (_knob >= 63)
			return points[8];

		// 0x4725: a - (a - b) * frac / 8, signed or unsigned 24 bit, Keil 32 bit long math
		auto toLong = [this](Word _w) -> int32_t
		{
			if (isSigned && (_w & 0x800000))
				return static_cast<int32_t>(_w | 0xff000000);
			return static_cast<int32_t>(_w);
		};
		const int32_t a = toLong(points[idx]);
		const int32_t b = toLong(points[idx + 1]);
		const int32_t r = a - ((a - b) * static_cast<int32_t>(frac)) / 8;
		return static_cast<Word>(r) & 0xffffff;
	}

	std::optional<std::string> Rom::load(const std::string& _path)
	{
		std::ifstream f(_path, std::ios::binary);
		if (!f)
			return "cannot open " + _path;
		m_rom.assign(std::istreambuf_iterator<char>(f), {});
		if (m_rom.size() != Size)
			return "expected a 64 KB EPROM image";
		if (sha256hex(m_rom.data(), m_rom.size()) != g_hashDL4_103)
			return "unknown image: only DL4 1.03 (sha256 " + std::string(g_hashDL4_103) + ") is supported";

		m_main = words(g_mainPtr, g_mainCount);

		for (int m = 0; m < ModelCount; ++m)
		{
			const auto count = u16(g_overlayTable + 4 * m);
			const auto ptr = u16(g_overlayTable + 4 * m + 2);
			m_overlays[m] = count ? words(ptr, count) : std::vector<Word>{};

			m_tables[m] = {};
			for (int k = 0; k < 6; ++k)
			{
				if (const auto p = u16(g_paramArrays + 0x20 * k + 2 * m))
					parseTable(p, k, m_tables[m]);
			}
		}

		for (int c = 0; c < 16; ++c)
			m_switchToModel[c] = u16(g_switchTable + 2 * c);
		for (int m = 0; m < ModelCount; ++m)
			m_algo[m] = m_rom[g_algoTable + m];

		return {};
	}

	std::vector<Word> Rom::words(const uint32_t _ptr, const uint32_t _count) const
	{
		std::vector<Word> res;
		res.reserve(_count);
		for (uint32_t i = 0; i < _count; ++i)
		{
			const auto p = _ptr + 4 * i;
			res.push_back(m_rom[p + 1] << 16 | m_rom[p + 2] << 8 | m_rom[p + 3]);
		}
		return res;
	}

	// format walked by 0x40D1: {type, n, addr[n], data[n]} ... 0xFF
	void Rom::parseTable(uint16_t _ptr, const int _array, ModelTable& _dst) const
	{
		uint32_t p = _ptr;
		while (m_rom[p] != 0xff)
		{
			const auto type = m_rom[p];
			const auto n = m_rom[p + 1];
			const auto addrs = p + 2;
			auto q = addrs + 2 * n;

			for (uint32_t i = 0; i < n; ++i)
			{
				const auto addr = u16(addrs + 2 * i);
				if (type == 0)
				{
					const Param param{addr, static_cast<Word>(m_rom[q + 1] << 16 | m_rom[q + 2] << 8 | m_rom[q + 3])};
					(_array == 0 ? _dst.constants : _dst.knobConstants[_array]).push_back(param);
					q += 4;
				}
				else
				{
					Curve c{addr, m_rom[q] == 0, {}};
					for (int j = 0; j < 9; ++j)
						c.points[j] = m_rom[q + 1 + 3 * j] << 16 | m_rom[q + 2 + 3 * j] << 8 | m_rom[q + 3 + 3 * j];
					if (type < _dst.knobs.size())
						_dst.knobs[type].push_back(c);
					q += 28;
				}
			}
			p = q;
		}
	}
}
