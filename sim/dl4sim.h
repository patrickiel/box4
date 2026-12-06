#pragma once
// Runs the DL4's DSP56364 program on the dsp56300 emulator and plays the 8051's part on the SPI link.

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "dl4rom.h"

namespace dsp56k
{
	class DSP;
	class Memory;
	class Peripherals56362;
	class PeripheralsNop;
	class DefaultMemoryValidator;
}

namespace dl4
{
	class Sim
	{
	public:
		explicit Sim(const Rom& _rom);
		~Sim();

		// boot the main program and wait until it listens on SHI. false if it never does
		bool boot();

		// What the 8051 does on a model change (0x321C/0x32CE): overlay, constants, all knob curves.
		// Queued: the words go out while process() runs, as the 8051 sends them while the DSP plays
		void setModel(int _model, const std::array<uint8_t, 6>& _knobs);

		// footswitch on/off: parameter $0B crossfades the dry signal (7FFFFF = bypassed) and the effect
		void setBypass(bool _bypass);

		// one knob moved: re-send the curves of that knob (0x40D1 with R5 = knob)
		void setKnob(int _knob, uint8_t _value);

		// run the DSP on silence until every queued word has been taken. Returns false on timeout
		bool flush();

		// stereo in, stereo out, interleaved floats at Rom::SampleRate
		void process(const float* _in, float* _out, size_t _frames);

		uint64_t instructions() const;
		uint32_t pc() const;
		Word peek(char _area, uint32_t _addr) const;
		void debugPcHistogram(uint32_t _instructions);

	private:
		void send(Word _w) { m_txQueue.push_back(_w & 0xffffff); }
		void sendList(const std::vector<Param>& _params);
		std::vector<Param> curvesFor(int _knob) const;
		uint32_t hostTick();
		void step(uint32_t _instructions);
		bool shiBusy() const;
		bool waitListState(int _maxFrames);
		void feedOne(bool _raiseInterrupt);

		mutable bool m_hostQuery = false;	// our own HCSR reads must not feed words
		uint64_t m_holdUntil = 0;			// instruction count before which the host sends nothing

		const Rom& m_rom;
		std::unique_ptr<dsp56k::DefaultMemoryValidator> m_validator;
		std::unique_ptr<dsp56k::Peripherals56362> m_periphX;
		std::unique_ptr<dsp56k::PeripheralsNop> m_periphY;
		std::unique_ptr<dsp56k::Memory> m_mem;
		std::unique_ptr<dsp56k::DSP> m_dsp;

		int m_model = 0;
		std::array<uint8_t, 6> m_knobs{};

		std::deque<Word> m_txQueue;				// words the 8051 still has to clock out
		std::deque<std::array<Word, 2>> m_in;		// frames waiting for the ESAI receiver
		std::deque<std::array<Word, 2>> m_out;		// frames the ESAI transmitter produced
	};
}
