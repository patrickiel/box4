#pragma once
// Layout of the DL4 1.03 EPROM image, as recovered from its 8051 firmware (see dumps/NOTES.md).
// Nothing from the ROM is stored here: the user supplies the image and it is read at run time.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dl4
{
	using Word = uint32_t;	// one 24-bit DSP word

	struct Param
	{
		uint16_t addr;		// DSP parameter index: written to X:($13 + addr)
		Word value;
	};

	struct Curve
	{
		uint16_t addr;
		bool isSigned;
		std::array<Word, 9> points;

		// 0x46AD: knob value 0..64 → DSP word (piecewise linear across 8 segments)
		Word eval(uint8_t _knob) const;
	};

	struct ModelTable
	{
		std::vector<Param> constants;			// array 0, type 0 records
		std::array<std::vector<Curve>, 6> knobs;	// knobs[k]: curves driven by knob k (1..5)
		std::array<std::vector<Param>, 6> knobConstants;	// type 0 records found in knob arrays
	};

	class Rom
	{
	public:
		static constexpr size_t Size = 65536;
		static constexpr int ModelCount = 16;
		static constexpr uint32_t SampleRate = 46875;	// 12 MHz / 256, see NOTES.md

		// returns an error message, or nothing on success
		std::optional<std::string> load(const std::string& _path);

		const std::vector<Word>& mainProgram() const { return m_main; }
		const std::vector<Word>& overlay(int _model) const { return m_overlays[_model]; }
		const ModelTable& table(int _model) const { return m_tables[_model]; }

		// 4-bit code of the rotary switch on P1.4-7 → model index (table at 0x8C0E)
		int modelForSwitchCode(int _code) const { return m_switchToModel[_code & 15]; }

		// DSP algorithm number for a model (byte table at 0x4B14), sent as the header of command $0F
		int algorithm(int _model) const { return m_algo[_model]; }

	private:
		std::vector<Word> words(uint32_t _ptr, uint32_t _count) const;
		void parseTable(uint16_t _ptr, int _array, ModelTable& _dst) const;
		uint16_t u16(uint32_t _off) const { return static_cast<uint16_t>(m_rom[_off] << 8 | m_rom[_off + 1]); }

		std::vector<uint8_t> m_rom;
		std::vector<Word> m_main;
		std::array<std::vector<Word>, ModelCount> m_overlays;
		std::array<ModelTable, ModelCount> m_tables;
		std::array<int, 16> m_switchToModel{};
		std::array<int, ModelCount> m_algo{};
	};
}
