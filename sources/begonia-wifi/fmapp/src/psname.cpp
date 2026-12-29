// SPDX-License-Identifier: GPL-2.0
#include "psname.h"

#include <algorithm>
#include <map>
#include <set>

namespace {

const std::u32string BLANKS = U" \t ";
const std::u32string DECOR = U" \t <>=-*_.|~";
constexpr double STATIC = 4.0;	// s: shown this long in one go, a fragment is not scrolling
constexpr double PAGE = 5.0;	// s: texts shown this long each are separate messages
constexpr double GLITCH = 1.0;	// s: a corrupted copy of a text, shown between two good ones

bool isLetter(char32_t c)
{
	return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') || c >= 0xc0;
}

std::u32string trim(const std::u32string &s, const std::u32string &chars)
{
	const size_t b = s.find_first_not_of(chars);
	if (b == std::u32string::npos)
		return {};
	return s.substr(b, s.find_last_not_of(chars) - b + 1);
}

// a PS fragment that can be part of a name: no arrows around it, not a
// phone number, the time or "TEL:"
std::u32string clean(const std::u32string &ps)
{
	std::u32string t = trim(ps, DECOR);
	if (t.empty() || t.back() == U':' || std::none_of(t.begin(), t.end(), isLetter))
		return {};
	return t;
}

bool startsWith(const std::u32string &a, const std::u32string &b)
{
	return a.size() >= b.size() && a.compare(0, b.size(), b) == 0;
}

bool endsWith(const std::u32string &a, const std::u32string &b)
{
	return a.size() >= b.size() && a.compare(a.size() - b.size(), b.size(), b) == 0;
}

// characters a scrolled by: the longest end of a that starts b (3 or more)
int overlap(const std::u32string &a, const std::u32string &b)
{
	for (int k = int(std::min(a.size(), b.size())) - 1; k >= 3; --k)
		if (endsWith(a, b.substr(0, k)))
			return k;
	return 0;
}

// the same text with a character or two corrupted
bool similar(const std::u32string &a, const std::u32string &b)
{
	if (a.size() != b.size())
		return false;
	int diff = 0;
	for (size_t i = 0; i < a.size(); ++i)
		diff += a[i] != b[i];
	return diff <= 2;
}

std::vector<std::u32string> words(const std::u32string &t)
{
	std::vector<std::u32string> w;
	size_t i = 0;
	while ((i = t.find_first_not_of(BLANKS, i)) != std::u32string::npos) {
		const size_t e = t.find_first_of(BLANKS, i);
		w.push_back(t.substr(i, e == std::u32string::npos ? e : e - i));
		i = e;
	}
	return w;
}

std::u32string join(const std::vector<std::u32string> &w, size_t n)
{
	std::u32string s;
	for (size_t i = 0; i < n && i < w.size(); ++i)
		s += (i ? U" " : U"") + w[i];
	return s;
}

// "RADIO WAVE RADIO WAVE" -> "RADIO WAVE"
std::u32string unrepeat(const std::u32string &text)
{
	const auto w = words(text);
	for (size_t n = 1; n <= w.size() / 2; ++n) {
		if (w.size() % n)
			continue;
		bool rep = true;
		for (size_t i = n; i < w.size() && rep; ++i)
			rep = w[i] == w[i % n];
		if (rep)
			return join(w, n);
	}
	return join(w, w.size());
}

} // namespace

void PsName::add(const std::u32string &ps, double now)
{
	if (!m_seq.empty())
		m_seq.back().dur = now - m_seq.back().start;
	m_seq.push_back({trim(ps, BLANKS), clean(ps), now, -1});
	if (m_seq.size() > 200)
		m_seq.erase(m_seq.begin(), m_seq.end() - 200);
}

std::u32string PsName::name(double now) const
{
	// what was shown and how long; the first text (shown before the station
	// was tuned) and the one still shown were shown longer, maybe
	struct Shown { std::u32string raw, t; double d; bool partial; };
	std::vector<Shown> seq;
	for (size_t i = 0; i < m_seq.size(); ++i) {
		const Entry &e = m_seq[i];
		seq.push_back({e.raw, e.frag, e.dur >= 0 ? e.dur : now - e.start, i == 0 || e.dur < 0});
		// "RadioOne", "RбdioOne" for a moment, "RadioOne": shown once
		const size_t n = seq.size();
		if (n >= 3 && !seq[n - 1].t.empty() && seq[n - 1].t == seq[n - 3].t &&
		    seq[n - 2].d < GLITCH && similar(seq[n - 2].raw, seq[n - 1].raw)) {
			seq[n - 3].d += seq[n - 2].d + seq[n - 1].d;
			seq[n - 3].partial = seq[n - 3].partial || seq[n - 1].partial;
			seq.resize(n - 2);
		}
	}

	// each text: how long it is shown in one go (a partial showing is a
	// lower bound)
	struct Stat { double sum = 0, lower = 0; int n = 0; };
	std::map<std::u32string, Stat> stat;
	double longest = -1;
	for (const auto &s : seq) {
		if (s.t.empty())
			continue;
		Stat &st = stat[s.t];
		if (s.partial) {
			st.lower = std::max(st.lower, s.d);
		} else {
			st.sum += s.d;
			++st.n;
		}
		longest = std::max(longest, s.d);
	}
	if (longest < 0)
		return {};
	const auto typical = [](const Stat &st) { return std::max(st.n ? st.sum / st.n : 0.0, st.lower); };

	// units: fragments merged where the text scrolled a character at a
	// time; cycles: units until a fragment comes again
	using Unit = std::pair<std::u32string, std::u32string>;	// raw of the first, text
	std::vector<std::vector<Unit>> cycles;
	std::vector<Unit> units;
	std::set<std::u32string> seen;
	std::u32string cur, curRaw;
	bool have = false;
	for (const auto &s : seq) {
		if (s.t.empty() || seen.count(s.t)) {
			if (have)
				units.push_back({curRaw, cur});
			have = false;
			if (s.t.empty())
				continue;
			cycles.push_back(units);
			units.clear();
			seen.clear();
		}
		seen.insert(s.t);
		const int k = have ? overlap(cur, s.t) : 0;
		if (k) {
			cur += s.t.substr(k);
		} else {
			if (have)
				units.push_back({curRaw, cur});
			cur = s.t;
			curRaw = s.raw;
			have = true;
		}
	}
	if (have)
		units.push_back({curRaw, cur});
	const size_t complete = cycles.size();
	cycles.push_back(units);

	// separate messages: several texts shown 5 s and more each — the name,
	// "ADVERT" (an ad)... — the name is the one shown longest in one go
	std::u32string best;
	std::vector<std::pair<std::u32string, double>> pages;
	for (const auto &[t, st] : stat)
		if (typical(st) >= PAGE)
			pages.push_back({t, typical(st)});
	if (pages.size() >= 2) {
		best = std::max_element(pages.begin(), pages.end(),
			[](const auto &a, const auto &b) { return a.second < b.second; })->first;
	} else {
		// a name kept in PS: the fragment shown longest, if much longer
		// than the rest
		std::vector<double> rest;
		for (const auto &s : seq)
			if (!s.t.empty() && s.d < longest)
				rest.push_back(s.d);
		std::sort(rest.begin(), rest.end());
		if (longest >= STATIC && (rest.empty() || longest >= 1.8 * rest[rest.size() / 2])) {
			std::vector<std::pair<std::u32string, double>> total;	// in order of appearance
			for (const auto &s : seq) {
				if (s.t.empty() || s.d < STATIC)
					continue;
				auto it = std::find_if(total.begin(), total.end(),
						       [&](const auto &p) { return p.first == s.t; });
				if (it == total.end())
					total.push_back({s.t, s.d});
				else
					it->second += s.d;
			}
			best = std::max_element(total.begin(), total.end(),
				[](const auto &a, const auto &b) { return a.second < b.second; })->first;
		}
	}
	if (!best.empty()) {
		// a text not yet seen whole may be shown longer still
		const double bt = typical(stat[best]);
		for (const auto &[t, st] : stat)
			if (t != best && !st.n && st.lower < bt)
				return {};
		// a unit that scrolled into it is the full name
		std::u32string full = best;
		for (const auto &us : cycles)
			for (const auto &u : us)
				if ((endsWith(u.second, best) || startsWith(u.second, best)) &&
				    u.second.size() > full.size())
					full = u.second;
		return full;
	}

	// text scrolled through PS: the words of one cycle, from "<<" if any
	if (!complete && now - m_seq.front().start < 12)
		return {};		// wait for a whole cycle
	std::vector<std::pair<std::u32string, double>> votes;
	for (size_t i = 0; i < cycles.size(); ++i) {
		auto us = cycles[i];
		if (us.empty())
			continue;
		auto j = std::find_if(us.begin(), us.end(),
				      [](const Unit &u) { return !u.first.empty() && u.first[0] == U'<'; });
		if (j != us.end())
			std::rotate(us.begin(), j, us.end());
		std::u32string text;
		for (const auto &u : us)
			text += (text.empty() ? U"" : U" ") + u.second;
		text = trim(unrepeat(text).substr(0, 32), BLANKS);
		auto it = std::find_if(votes.begin(), votes.end(),
				       [&](const auto &p) { return p.first == text; });
		const double v = i < complete ? 1.0 : 0.5;
		if (it == votes.end())
			votes.push_back({text, v});
		else
			it->second += v;
	}
	if (votes.empty())
		return {};
	return std::max_element(votes.begin(), votes.end(), [](const auto &a, const auto &b) {
		return a.second < b.second || (a.second == b.second && a.first.size() < b.first.size());
	})->first;
}
