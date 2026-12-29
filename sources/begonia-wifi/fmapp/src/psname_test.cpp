// SPDX-License-Identifier: GPL-2.0
// PS sequences recorded on 29.12.2026 (fm_tool; station names, numbers and frequencies changed) and a
// word-scrolling one; build on the PC: g++ -std=c++17 psname.cpp psname_test.cpp
// (warnings about codecvt are expected)
#include "psname.h"
#include <codecvt>
#include <cstdio>
#include <locale>
#include <string>
#include <vector>

static std::string u8(const std::u32string &s)
{
	return std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t>().to_bytes(s);
}

static int fails;

static void check(const char *title, const std::vector<std::pair<double, std::u32string>> &ev,
		  double base, const std::vector<std::pair<double, std::u32string>> &want)
{
	for (const auto &[t, name] : want) {
		PsName p;
		for (const auto &[te, ps] : ev)
			if (te <= t)
				p.add(ps, base + te);
		const auto got = p.name(base + t);
		const bool ok = got == name;
		fails += !ok;
		std::printf("%-12s t=%4.0f: %-22s %s\n", title, t, ("'" + u8(got) + "'").c_str(),
			    ok ? "ok" : ("FAIL, want '" + u8(name) + "'").c_str());
	}
}

// every half second up to the last event + 10 s: never one of the bad names
static void never(const char *title, const std::vector<std::pair<double, std::u32string>> &ev,
		  double base, const std::vector<std::u32string> &bad)
{
	int seen = 0;
	for (double t = 0; t <= ev.back().first + 10; t += 0.5) {
		PsName p;
		for (const auto &[te, ps] : ev)
			if (te <= t)
				p.add(ps, base + te);
		const auto got = p.name(base + t);
		for (const auto &b : bad)
			if (got == b) {
				std::printf("%-12s t=%4.1f: '%s' FAIL\n", title, t, u8(got).c_str());
				++seen;
			}
	}
	fails += seen;
	if (!seen)
		std::printf("%-12s never a bad name: ok\n", title);
}

int main()
{
	const double base = 5000;	// steady clock: seconds since boot
	check("RadioOne", {{0, U""}, {6, U"RadioOne"}, {16, U" ADVERT"}, {21, U"12345678"},
			   {24, U" 17:41"}, {29, U" 17.41"}, {31, U"RadioOne"}, {31.25, U"RбdioOne"},
			   {31.5, U"RadioOne"}, {42, U" ADVERT"}, {47, U"12345678"}},
	      // 20: " ADVERT" is still shown, how long is not known yet
	      base, {{5, U""}, {8, U""}, {10, U"RadioOne"}, {20, U""}, {22, U"RadioOne"},
		     {45, U"RadioOne"}, {60, U"RadioOne"}});
	// 29.12.2026 18:45: " ADVERT" for 9 s, almost as long as the name
	const std::vector<std::pair<double, std::u32string>> one2{
		{3.8, U"RadioOne"}, {14.5, U" ADVERT"}, {23.5, U" 18:43"}, {27.6, U" 18.43"},
		{34.9, U"RadioOne"}, {44.8, U" ADVERT"}, {51.1, U"12345678"}, {53.3, U" 18:43"},
		{58.1, U" 18.43"}, {61.8, U" 18:43"}, {68.1, U"RadioOne"}};
	check("RadioOne 2", one2, base, {{8, U"RadioOne"}, {16, U""}, {25, U"RadioOne"},
					 {40, U"RadioOne"}, {50, U"RadioOne"}, {75, U"RadioOne"}});
	never("RadioOne 2", one2, base, {U"ADVERT", U"RadioOne ADVERT", U"ADVERT RadioOne"});
	// the same, tuned in 2.5 s before the name went away
	std::vector<std::pair<double, std::u32string>> one3{{12, U"RadioOne"}};
	one3.insert(one3.end(), one2.begin() + 1, one2.end());
	check("RadioOne 3", one3, base, {{20, U""}, {40, U""}, {46, U"RadioOne"}, {75, U"RadioOne"}});
	never("RadioOne 3", one3, base, {U"ADVERT", U"RadioOne ADVERT", U"ADVERT RadioOne"});
	check("RADIO WAVE", {{0, U""}, {2, U"RADIO WA"}, {5, U"DIO WAVE"}, {19, U"17.44:47"},
			     {20, U"17:44:48"}, {22, U" RADIO"}, {24, U"  WAVE"}, {26, U"RADIO WA"},
			     {27, U"ADIO WAV"}, {28, U"DIO WAVE"}, {30, U"17:44:57"}},
	      base, {{4, U""}, {9, U""}, {12, U"RADIO WAVE"}, {19, U"RADIO WAVE"}, {29, U"RADIO WAVE"},
		     {45, U"RADIO WAVE"}});
	std::vector<std::pair<double, std::u32string>> autoev{{0, U""}}, auto35{{0, U""}};
	const std::u32string seq[] = {U"RADIO>>", U"FM 99.9", U"<<CITY"};
	for (int i = 0; i < 9; ++i) {
		autoev.push_back({1 + 2 * i, seq[i % 3]});
		auto35.push_back({1 + 3.5 * i, seq[i % 3]});
	}
	check("CITY (2 s)", autoev, base, {{3, U""}, {6, U""}, {8, U"CITY RADIO FM 99.9"},
					   {19, U"CITY RADIO FM 99.9"}});
	check("CITY (3,5 s)", auto35, base, {{5, U""}, {12, U"CITY RADIO FM 99.9"},
					     {30, U"CITY RADIO FM 99.9"}});
	check("Кириллица", {{0, U""}, {1, U"<<ЕВРОПА"}, {3, U"ПЛЮС>>"}, {5, U"<<ЕВРОПА"}},
	      base, {{2, U""}, {6, U"ЕВРОПА ПЛЮС"}});
	std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
	return fails != 0;
}
