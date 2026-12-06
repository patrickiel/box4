#include "dl4sim.h"

#include <algorithm>
#include <cstdio>
#include <map>

#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/jit.h"
#include "dsp56kEmu/memory.h"
#include "dsp56kEmu/peripherals.h"
#include "dsp56kEmu/shi.h"

namespace dl4
{
	namespace
	{
		constexpr dsp56k::TWord g_externalMemory = 0x200000;	// AAR0 = $2003B2: DRAM, X and Y shared
		constexpr uint32_t g_shiHrne = 17;						// HCSR: receive FIFO not empty
		constexpr uint32_t g_extal = 15000000;					// PCTL $2D0013 → 100 MHz core; the sample clock is set below

		// The 8051 (12 MHz, 1 µs per machine cycle) bit-bangs a 24 bit word in roughly 100 µs, i.e. about
		// 10000 DSP cycles. Faster than the real pace is fine as long as the DSP keeps up, which it does
		// since it waits for each word. A shorter period keeps model changes quick in offline runs.
		constexpr uint32_t g_hostPeriod = 600;					// instructions between two host words
		constexpr uint32_t g_holdAfterList = 3 * 2 * 1066;		// three frames of two ESAI slots
	}

	Sim::Sim(const Rom& _rom) : m_rom(_rom)
	{
		m_validator = std::make_unique<dsp56k::DefaultMemoryValidator>();
		m_periphX = std::make_unique<dsp56k::Peripherals56362>();
		m_periphY = std::make_unique<dsp56k::PeripheralsNop>();
		m_mem = std::make_unique<dsp56k::Memory>(*m_validator, 0x10000, 0x800000, g_externalMemory);
		m_dsp = std::make_unique<dsp56k::DSP>(*m_mem, m_periphX.get(), m_periphY.get());

		m_periphX->setDeviceId(0x364);

		// The SHI handler starts at P:$45, inside the vector table (P:$44 is a JSR to it), and runs on to $5x as
		// ordinary code. The JIT compiles such blocks as two-word fast interrupts unless told otherwise
		auto cfg = m_dsp->getJit().getConfig();
		cfg.dynamicFastInterrupts = true;
		cfg.doLoopExitOnPendingInterrupt = true;
		m_dsp->getJit().setConfig(cfg);
		auto& clock = m_periphX->getEsaiClock();
		clock.setExternalClockFrequency(g_extal);
		clock.setSamplerate(Rom::SampleRate);

		auto& esai = m_periphX->getEsai();
		// ESAI network mode, 2 slots (TCCR/RCCR TDC = 1): slot 0 left, slot 1 right
		esai.setReadRxCallback([this](uint64_t& _idx, dsp56k::Audio::RxFrame& _f)
		{
			_f.resize(2);
			std::array<Word, 2> fr{0, 0};
			if (!m_in.empty()) { fr = m_in.front(); m_in.pop_front(); }
			_f[0] = {fr[0], 0, 0, 0};
			_f[1] = {fr[1], 0, 0, 0};
			++_idx;
		});
		esai.setWriteTxCallback([this](uint64_t& _idx, const dsp56k::Audio::TxFrame& _f)
		{
			m_out.push_back({_f.size() > 0 ? _f[0][0] : 0, _f.size() > 1 ? _f[1][0] : 0});
			++_idx;
		});

		// the 8051's side of the SPI link runs alongside the DSP, as on the board
		m_periphX->setExecCallback([this]() { return hostTick(); });
		// and while the DSP busy-waits for the next word inside its SHI interrupt (a long interrupt,
		// where the emulator does not run peripherals), the 8051 clocks it in then
		m_periphX->getSHI().setCallbackPoll([this]()
		{
			if (!m_hostQuery)
				feedOne(false);
		});
	}

	Sim::~Sim()
	{
		m_dsp.reset();
	}

	uint64_t Sim::instructions() const { return m_dsp->getInstructionCounter(); }
	uint32_t Sim::pc() const { return m_dsp->getPC().toWord(); }

	Word Sim::peek(const char _area, const uint32_t _addr) const
	{
		const auto area = _area == 'p' ? dsp56k::MemArea_P : _area == 'y' ? dsp56k::MemArea_Y : dsp56k::MemArea_X;
		return m_mem->get(area, _addr);
	}

	void Sim::debugPcHistogram(const uint32_t _instructions)
	{
		std::map<uint32_t, uint32_t> hist;
		const auto target = m_dsp->getInstructionCounter() + _instructions;
		uint64_t execs = 0;
		while (m_dsp->getInstructionCounter() < target && execs++ < 4ull * _instructions)
		{
			m_dsp->exec();
			++hist[m_dsp->getPC().toWord()];
		}
		std::vector<std::pair<uint32_t, uint32_t>> v(hist.begin(), hist.end());
		std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second > b.second; });
		for (size_t i = 0; i < v.size() && i < 12; ++i)
			std::fprintf(stderr, "  pc %06x  %u\n", v[i].first, v[i].second);
	}

	void Sim::step(const uint32_t _instructions)
	{
		const auto target = m_dsp->getInstructionCounter() + _instructions;
		uint64_t execs = 0;
		while (m_dsp->getInstructionCounter() < target && execs++ < 4ull * _instructions)
			m_dsp->exec();
	}

	bool Sim::shiBusy() const
	{
		m_hostQuery = true;
		const bool busy = (m_periphX->getSHI().read(dsp56k::SHI::HCSR) >> g_shiHrne) & 1;
		m_hostQuery = false;
		return busy;
	}

	void Sim::feedOne(const bool _raiseInterrupt)
	{
		auto& shi = m_periphX->getSHI();
		// the 8051 waits for HREQ before it clocks a word: the DSP has taken the previous one
		if (!m_txQueue.empty() && shi.isEnabled() && instructions() >= m_holdUntil && !shiBusy())
		{
			const auto w = m_txQueue.front();
			shi.exchange(w, _raiseInterrupt);
			m_txQueue.pop_front();
			// A list ends with a negative word. The DSP keeps it at X:$99 and applies it in its next audio interrupt;
			// a second list before that replaces it. The 8051 needs about 100 µs a word, several sample periods, so it
			// never does that: hold the next word for three frames
			if (w & 0x800000)
				m_holdUntil = instructions() + g_holdAfterList;
		}
	}

	uint32_t Sim::hostTick()
	{
		feedOne(true);
		return g_hostPeriod;
	}

	bool Sim::boot()
	{
		// The 8051 sends the program through the boot ROM's SHI loader. The result is the same as
		// writing it to P:0 and starting at the reset vector, which is what happens here
		const auto& prog = m_rom.mainProgram();
		for (size_t i = 0; i < prog.size(); ++i)
			m_mem->set(dsp56k::MemArea_P, static_cast<dsp56k::TWord>(i), prog[i]);
		m_dsp->setPC(0);

		for (int i = 0; i < 2000; ++i)
		{
			step(1000);
			if (m_periphX->getSHI().isEnabled())
			{
				step(20000);	// let it reach the idle loop
				// 0x30EA: the list the 8051 sends right after the program is up. $0B: effect on
				// (0x4086 sends 0 here for bypass), $162 ← 7F24C4, $1B5 (X:$1C8, the output gain at P:$2FB)
				sendList({{0x0b, 0x7fffff}, {0x162, 0x7f24c4}, {0x1b5, 0x7fffff}});
				const bool ok = flush();
				m_out.clear();
				return ok;
			}
		}
		return false;
	}

	bool Sim::flush()
	{
		for (int i = 0; i < 20000 && (!m_txQueue.empty() || shiBusy()); ++i)
			step(1000);
		// the DSP applies parameter lists from its audio interrupt and fades around overlay loads
		step(200000);
		m_out.clear();
		if (!m_txQueue.empty())
		{
			std::fprintf(stderr, "flush: %zu words left, pc %06x, %llu instructions\n", m_txQueue.size(), pc(), static_cast<unsigned long long>(instructions()));
			m_hostQuery = true;
			std::fprintf(stderr, "  HCSR %06x  SR %06x  SP %u\n", m_periphX->getSHI().read(dsp56k::SHI::HCSR), m_dsp->getSR().toWord(), m_dsp->ssIndex());
			m_hostQuery = false;
			const auto i0 = instructions();
			debugPcHistogram(100000);
			std::fprintf(stderr, "  %llu instructions in that run\n", static_cast<unsigned long long>(instructions() - i0));
		}
		return m_txQueue.empty();
	}

	void Sim::sendList(const std::vector<Param>& _params)
	{
		if (_params.empty())
			return;
		send(0x16);
		for (const auto& p : _params)
		{
			send(p.addr);
			send(p.value);
		}
		send(0xffffff);
	}

	std::vector<Param> Sim::curvesFor(const int _knob) const
	{
		std::vector<Param> res;
		for (const auto& c : m_rom.table(m_model).knobs[_knob])
			res.push_back({c.addr, c.eval(m_knobs[_knob])});
		return res;
	}

	// the DSP's list state machine, X:$162 (P:$247): 1 fade out, 2 apply list, 3 fade in, 4 waits for an overlay
	bool Sim::waitListState(const int _maxFrames)
	{
		for (int i = 0; i < _maxFrames; ++i)
		{
			step(2 * 1100);
			const auto st = peek('x', 0x162);
			if (m_txQueue.empty() && !shiBusy() && (st == 0 || st == 4))
				return true;
		}
		return false;
	}

	void Sim::setModel(const int _model, const std::array<uint8_t, 6>& _knobs)
	{
		m_model = _model;
		m_knobs = _knobs;

		// 0x321C: list $0F with the algorithm as its header. The DSP fades out, selects the algorithm
		// (X:$1F) and compares the overlay it needs (X:$57 + algo) with the one it has (X:$56)
		send(0x0f);
		send(static_cast<Word>(m_rom.algorithm(_model)));
		send(0xffffff);
		flush();
		waitListState(4000);

		// 0x48CB asks with $14; state 4 means the overlay has to come
		const auto& ov = m_rom.overlay(_model);
		if (peek('x', 0x162) == 4 && !ov.empty())
		{
			// 0x4982: command $13, count, words → P:$35A
			send(0x13);
			send(static_cast<Word>(ov.size()));
			for (auto w : ov)
				send(w);
			flush();
			waitListState(4000);
		}

		sendList(m_rom.table(_model).constants);
		for (int k = 1; k <= 5; ++k)
			sendList(curvesFor(k));
		flush();
	}

	void Sim::setBypass(const bool _bypass)
	{
		// 0x401A (bypass) / 0x4086 (on); both also set $162 ← 7F24C4
		sendList({{0x0b, _bypass ? 0x7fffffu : 0u}, {0x162, 0x7f24c4}});
	}

	void Sim::setKnob(const int _knob, const uint8_t _value)
	{
		m_knobs[_knob] = _value;
		sendList(curvesFor(_knob));
	}

	void Sim::process(const float* _in, float* _out, const size_t _frames)
	{
		auto toDsp = [](float _f) -> Word
		{
			_f = std::clamp(_f, -1.0f, 0.9999999f);
			return static_cast<Word>(static_cast<int32_t>(_f * 8388608.0f)) & 0xffffff;
		};
		auto fromDsp = [](Word _w) -> float
		{
			const int32_t s = (_w & 0x800000) ? static_cast<int32_t>(_w | 0xff000000) : static_cast<int32_t>(_w);
			return static_cast<float>(s) / 8388608.0f;
		};

		for (size_t i = 0; i < _frames; ++i)
			m_in.push_back({toDsp(_in[2 * i]), toDsp(_in[2 * i + 1])});

		for (int guard = 0; m_out.size() < _frames && guard < 100000; ++guard)
			step(512);

		for (size_t i = 0; i < _frames; ++i)
		{
			std::array<Word, 2> fr{0, 0};
			if (!m_out.empty()) { fr = m_out.front(); m_out.pop_front(); }
			_out[2 * i] = fromDsp(fr[0]);
			_out[2 * i + 1] = fromDsp(fr[1]);
		}
	}
}
