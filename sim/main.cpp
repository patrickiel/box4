// dl4sim: run the DL4's DSP program offline.
//   dl4sim ROM [--model N] [--knobs t,r,tw,tz,mix] [--in in.wav | --impulse] [--seconds S] --out out.wav
//   dl4sim ROM --dump      print models, overlays and the parameter tables
// Knob values are 0..63, as the 8051 reads them (8-bit ADC >> 2).

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

#include "dl4rom.h"
#include "dl4sim.h"
#include "wav.h"

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::fprintf(stderr, "usage: %s ROM [--model N] [--knobs a,b,c,d,e] [--in f.wav|--impulse|--tone] [--seconds S] [--t0 S] --out f.wav | --dump\n", argv[0]);
		return 1;
	}
	dl4::Rom rom;
	if (auto err = rom.load(argv[1]))
	{
		std::fprintf(stderr, "%s\n", err->c_str());
		return 1;
	}

	int model = 0;
	std::array<uint8_t, 6> knobs{0, 32, 32, 32, 32, 32};
	std::string inFile, outFile, source = "impulse";
	double t0Seconds = 0.1;
	double seconds = 3.0;
	bool dump = false;

	for (int i = 2; i < argc; ++i)
	{
		const std::string a = argv[i];
		auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
		if (a == "--model") model = std::stoi(next());
		else if (a == "--knobs")
		{
			const auto s = next();
			int k = 1;
			for (size_t p = 0; p <= s.size() && k <= 5;)
			{
				const auto e = s.find(',', p);
				knobs[k++] = static_cast<uint8_t>(std::stoi(s.substr(p, e - p)));
				if (e == std::string::npos) break;
				p = e + 1;
			}
		}
		else if (a == "--in") { inFile = next(); source = "file"; }
		else if (a == "--impulse") source = "impulse";
		else if (a == "--tone") source = "tone";
		else if (a == "--seconds") seconds = std::stod(next());
		else if (a == "--t0") t0Seconds = std::stod(next());
		else if (a == "--out") outFile = next();
		else if (a == "--dump") dump = true;
	}

	if (dump)
	{
		std::printf("switch code -> model:");
		for (int c = 0; c < 16; ++c) std::printf(" %d", rom.modelForSwitchCode(c));
		std::printf("\n");
		for (int m = 0; m < dl4::Rom::ModelCount; ++m)
		{
			const auto& t = rom.table(m);
			std::printf("model %2d: overlay %3zu words, %3zu constants, curves k1..k5: %zu %zu %zu %zu %zu\n", m,
				rom.overlay(m).size(), t.constants.size(), t.knobs[1].size(), t.knobs[2].size(), t.knobs[3].size(),
				t.knobs[4].size(), t.knobs[5].size());
		}
		return 0;
	}

	if (model < 0 || model >= dl4::Rom::ModelCount || outFile.empty())
	{
		std::fprintf(stderr, "need --model 0..15 and --out\n");
		return 1;
	}

	const auto sr = dl4::Rom::SampleRate;
	const auto frames = static_cast<size_t>(seconds * sr);
	std::vector<float> in(2 * frames, 0.0f), out(2 * frames, 0.0f);

	if (source == "file")
	{
		if (!wav::readStereo(inFile, in, frames, sr))
		{
			std::fprintf(stderr, "cannot read %s (needs PCM16/24/float32 at %u Hz)\n", inFile.c_str(), sr);
			return 1;
		}
	}
	// test signals start at --t0 (default 100 ms), after the DSP's fade-in and bypass crossfade have settled
	const size_t t0 = static_cast<size_t>(sr * t0Seconds);
	if (source == "impulse")
	{
		if (t0 < frames)
			in[2 * t0] = in[2 * t0 + 1] = 0.5f;
	}
	else
	{
		// 200 ms burst of 440 Hz, then silence: echoes are easy to see
		for (size_t i = 0; t0 + i < frames && i < sr / 5; ++i)
			in[2 * (t0 + i)] = in[2 * (t0 + i) + 1] = 0.3f * static_cast<float>(std::sin(2.0 * M_PI * 440.0 * static_cast<double>(i) / sr));
	}

	dl4::Sim sim(rom);
	if (!sim.boot())
	{
		std::fprintf(stderr, "DSP did not enable its SHI port\n");
		return 2;
	}
	sim.setModel(model, knobs);
	sim.setBypass(false);
	if (!sim.flush())
	{
		std::fprintf(stderr, "DSP stopped taking SPI words\n");
		return 2;
	}
	if (std::getenv("DL4_DEBUG"))
	{
		std::fprintf(stderr, "after setModel, PC histogram:\n");
		sim.debugPcHistogram(200000);
		for (auto a : {0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u})
			std::fprintf(stderr, "  y:%02x = %06x\n", a, sim.peek('y', a));
		for (auto a : {0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u, 0x1eu, 0x1fu, 0x27u, 0x52u, 0x56u, 0x162u, 0x163u, 0x164u, 0x165u, 0x1c8u})
			std::fprintf(stderr, "  x:%03x = %06x\n", a, sim.peek('x', a));
		std::fprintf(stderr, "  y:26 = %06x\n", sim.peek('y', 0x26));
		for (auto a : {0x28u, 0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu})
			std::fprintf(stderr, "  x:%03x = %06x (delay line descriptors)\n", a, sim.peek('x', a));
	}

	constexpr size_t block = 256;
	for (size_t p = 0; p < frames; p += block)
	{
		const auto n = std::min(block, frames - p);
		sim.process(&in[2 * p], &out[2 * p], n);
	}

	if (std::getenv("DL4_DEBUG"))
	{
		for (uint32_t d = 0x28; d < 0x40; d += 4)
			std::fprintf(stderr, "desc x:%02x: %06x %06x %06x %06x\n", d, sim.peek('x', d), sim.peek('x', d + 1), sim.peek('x', d + 2), sim.peek('x', d + 3));
		uint32_t nz = 0, first = 0, last = 0;
		for (uint32_t a = 0x200000; a < 0x3a0000; ++a)
			if (sim.peek('x', a)) { if (!nz) first = a; last = a; ++nz; }
		std::fprintf(stderr, "external memory: %u nonzero words, %06x..%06x\n", nz, first, last);
		for (auto a : {0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu, 0x20u, 0x21u, 0x22u, 0x26u})
			std::fprintf(stderr, "  y:%02x = %06x\n", a, sim.peek('y', a));
		for (auto a : {0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x1dbu, 0x1dcu, 0x1ddu})
			std::fprintf(stderr, "  x:%03x = %06x\n", a, sim.peek('x', a));
	}
	if (!wav::writeStereoFloat(outFile, out, sr))
	{
		std::fprintf(stderr, "cannot write %s\n", outFile.c_str());
		return 1;
	}

	double peak = 0, rms = 0;
	for (auto v : out) { peak = std::max(peak, static_cast<double>(std::fabs(v))); rms += v * v; }
	std::printf("model %d: %zu frames, peak %.4f, rms %.6f, %llu DSP instructions\n", model, frames, peak,
		std::sqrt(rms / out.size()), static_cast<unsigned long long>(sim.instructions()));
	return 0;
}
