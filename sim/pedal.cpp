// pedalsim: run a DL4 / MM4 / FM4 EPROM image as the pedal does, 8051 firmware and DSP together.
//   pedalsim ROM [--model N | --code C] [--adc ch=v,...] [--at T:fs=S|T:model=N|T:code=C|T:adcN=V ...]
//            [--settle S] [--in f.wav | --impulse | --tone] [--t0 S] [--seconds S] [--no-skip] --out f.wav
// --adc sets raw 8 bit ADC readings; --knobs sets the knob channels (0..255 each, see NOTES.md for the order).
// --settle: seconds of silence after power-up before the input starts (boot, model load).
// --no-skip: run every turn of the DSP's waits (see Machine::setSkipWaits): slower, the same output.
// PEDAL_PEEK=13,18 (hex X addresses): at the end, print those DSP words, the live settings and the 8051's idata.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "machine.h"
#include "wav.h"

namespace
{
	std::vector<std::string> split(const std::string& _s, char _c)
	{
		std::vector<std::string> r;
		size_t p = 0;
		while (true)
		{
			const auto e = _s.find(_c, p);
			r.push_back(_s.substr(p, e == std::string::npos ? std::string::npos : e - p));
			if (e == std::string::npos) break;
			p = e + 1;
		}
		return r;
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::fprintf(stderr, "usage: %s ROM [--model N|--code C] [--adc ch=v,...] [--at T:fs=S|T:model=N|T:code=C|T:adcN=V ...] [--settle S] [--in f.wav|--impulse|--tone] [--t0 S] [--seconds S] --out f.wav\n", argv[0]);
		return 1;
	}
	dl4::Image image;
	if (auto err = dl4::loadImage(argv[1], image))
	{
		std::fprintf(stderr, "%s\n", err->c_str());
		return 1;
	}

	dl4::Machine m(image);
	bool skipWaits = true;
	std::string outFile, inFile, source = "impulse";
	double seconds = 3.0, t0 = 0.1, settle = 1.5;
	// timed control changes: --at T:fs=S | T:model=N | T:code=C | T:adcN=V
	struct Event { double t; std::string what; int value; };
	std::vector<Event> events;

	for (int i = 2; i < argc; ++i)
	{
		const std::string a = argv[i];
		auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
		if (a == "--model") m.setModel(std::stoi(next()));
		else if (a == "--code") m.setSwitchCode(std::stoi(next()));
		else if (a == "--adc")
		{
			for (const auto& kv : split(next(), ','))
			{
				const auto p = split(kv, '=');
				if (p.size() == 2) m.setAdc(std::stoi(p[0]), static_cast<uint8_t>(std::stoi(p[1])));
			}
		}
		else if (a == "--at")
		{
			const auto p = split(next(), ':');
			const auto kv = p.size() == 2 ? split(p[1], '=') : std::vector<std::string>{};
			if (kv.size() == 2) events.push_back({std::stod(p[0]), kv[0], std::stoi(kv[1])});
		}
		else if (a == "--settle") settle = std::stod(next());
		else if (a == "--seconds") seconds = std::stod(next());
		else if (a == "--t0") t0 = std::stod(next());
		else if (a == "--in") { inFile = next(); source = "file"; }
		else if (a == "--impulse") source = "impulse";
		else if (a == "--no-skip") skipWaits = false;
		else if (a == "--tone") source = "tone";
		else if (a == "--out") outFile = next();
	}

	const uint32_t sr = dl4::Machine::SampleRate;
	const auto frames = static_cast<size_t>(seconds * sr);
	std::vector<float> in(2 * frames, 0.0f), out(2 * frames, 0.0f);
	const auto s0 = static_cast<size_t>(t0 * sr);
	if (source == "file")
	{
		if (!wav::readStereo(inFile, in, frames, sr)) { std::fprintf(stderr, "cannot read %s\n", inFile.c_str()); return 1; }
	}
	else if (source == "impulse")
	{
		if (s0 < frames) in[2 * s0] = in[2 * s0 + 1] = 0.5f;
	}
	else
	{
		for (size_t i = 0; s0 + i < frames && i < sr / 5; ++i)
			in[2 * (s0 + i)] = in[2 * (s0 + i) + 1] = 0.3f * static_cast<float>(std::sin(2.0 * M_PI * 440.0 * static_cast<double>(i) / sr));
	}

	m.setSkipWaits(skipWaits);
	m.run(settle);
	std::fprintf(stderr, "%s: after %.2f s dsp %s, %llu words sent, %llu mcu cycles, %llu dsp instructions\n", image.name.c_str(), settle,
		m.dspRunning() ? "running" : "NOT running", static_cast<unsigned long long>(m.wordsToDsp()),
		static_cast<unsigned long long>(m.mcuCycles()), static_cast<unsigned long long>(m.dspInstructions()));
	if (std::getenv("PEDAL_DEBUG") && std::string(std::getenv("PEDAL_DEBUG")) == "1")
	{
		std::fprintf(stderr, "iram 70..7f:");
		for (int a = 0x70; a < 0x80; ++a) std::fprintf(stderr, " %02x", m.mcuIram(static_cast<uint8_t>(a)));
		std::fprintf(stderr, "\niram 88..9f:");
		for (int a = 0x88; a < 0xa0; ++a) std::fprintf(stderr, " %02x", m.mcuIram(static_cast<uint8_t>(a)));
		std::fprintf(stderr, "\nleds %06x  dsp pc %06x  mcu pc %04x\n", m.leds(), m.dspPc(), m.mcuPc());
		for (auto a : {0x1fu, 0x51u, 0x52u, 0x56u, 0x162u, 0x163u, 0x164u, 0x165u, 0x1c8u, 0x1eu})
			std::fprintf(stderr, "  x:%03x = %06x\n", a, m.peekX(a));
		std::map<int, int> pcs;
		for (int i = 0; i < 2000; ++i) { m.run(0.001); ++pcs[m.mcuPc() & 0xfff0]; }
		for (auto& [k, v] : pcs) if (v > 20) std::fprintf(stderr, "  mcu %04x: %d\n", k, v);
	}

	// process in blocks, applying control events at their times
	size_t done = 0;
	std::stable_sort(events.begin(), events.end(), [](const Event& x, const Event& y) { return x.t < y.t; });
	size_t ev = 0;
	while (done < frames)
	{
		size_t n = std::min<size_t>(256, frames - done);
		while (ev < events.size() && events[ev].t * sr <= done)
		{
			const auto& e = events[ev++];
			if (e.what == "fs") m.setFootswitchState(e.value);
			else if (e.what == "model") m.setModel(e.value);
			else if (e.what == "code") m.setSwitchCode(e.value);
			else if (e.what.rfind("adc", 0) == 0) m.setAdc(std::stoi(e.what.substr(3)), static_cast<uint8_t>(e.value));
		}
		m.process(&in[2 * done], &out[2 * done], n);
		done += n;
		// PEDAL_TRACE=64: print eight idata bytes from that address (hex) and the LEDs whenever they change
		if (const char* tr = std::getenv("PEDAL_TRACE"))
		{
			static std::string last;
			const auto a = static_cast<uint8_t>(std::stoi(tr, nullptr, 16));
			char buf[128]; int o = 0;
			for (int k = 0; k < 8; ++k) o += std::snprintf(buf + o, sizeof(buf) - static_cast<size_t>(o), " %02x", m.mcuIram(static_cast<uint8_t>(a + k)));
			std::snprintf(buf + o, sizeof(buf) - static_cast<size_t>(o), " leds %02x", m.leds() & 0x0f);
			if (last != buf) { last = buf; std::fprintf(stderr, "t %.3f iram[%02x..]%s\n", static_cast<double>(done) / sr, a, buf); }
		}
	}

	// PEDAL_PEEK=18,17: print these DSP X words (hex addresses) at the end, with the live settings
	if (const char* pk = std::getenv("PEDAL_PEEK"))
	{
		const auto s = m.liveSettings();
		std::fprintf(stderr, "live model %d knobs", s.model);
		for (const auto k : s.knobs) std::fprintf(stderr, " %d", k);
		std::fprintf(stderr, "\n");
		for (const auto& a : split(pk, ','))
			std::fprintf(stderr, "  x:%s = %06x\n", a.c_str(), m.peekX(static_cast<uint32_t>(std::stoul(a, nullptr, 16))));
		for (int a = 0; a < 256; ++a)
			std::fprintf(stderr, "%s%02x", a % 16 ? " " : a ? "\niram " : "iram ", m.mcuIram(static_cast<uint8_t>(a)));
		std::fprintf(stderr, "\n");
	}
	if (std::getenv("PEDAL_LEDS"))
		std::fprintf(stderr, "leds %08x  mode(0x85) %02x\n", m.leds(), m.mcuIram(0x85));
	float peak = 0; double rms = 0;
	for (auto v : out) { peak = std::max(peak, std::fabs(v)); rms += v * v; }
	rms = std::sqrt(rms / out.size());
	std::fprintf(stderr, "out: %zu frames, peak %.4f, rms %.6f, %llu words sent in total\n", frames, peak, rms, static_cast<unsigned long long>(m.wordsToDsp()));
	if (!outFile.empty() && !wav::writeStereoFloat(outFile, out, sr))
	{
		std::fprintf(stderr, "cannot write %s\n", outFile.c_str());
		return 1;
	}
	return 0;
}
