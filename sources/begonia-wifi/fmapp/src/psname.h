// SPDX-License-Identifier: GPL-2.0
// The name of a station from its RDS PS (8 characters, printed by fm_tool
// when it changes). Some stations keep their name there and now and then
// show an ad, a phone number or the time instead ("RadioOne"); others scroll
// text through it, a character at a time ("RADIO WA", "ADIO WAV", "DIO WAVE")
// or word by word ("<<CITY", "RADIO>>", "FM 99.9"). Plain C++: tested on
// the PC with psname_test.cpp.
#pragma once
#include <string>
#include <vector>

class PsName
{
public:
	void add(const std::u32string &ps, double now);
	std::u32string name(double now) const;	// empty: not known yet

private:
	struct Entry {
		std::u32string raw, frag;	// frag empty: not part of a name
		double start, dur;		// dur < 0: still shown
	};
	std::vector<Entry> m_seq;
};
