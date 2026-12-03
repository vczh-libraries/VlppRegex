#include "../../Source/Regex/Regex.h"
#include <initializer_list>

using namespace vl;
using namespace vl::collections;
using namespace vl::regex;
using namespace vl::regex::regex_replacer;

namespace TestReplacer_TestObjects
{
	template<typename T, typename TPattern>
	void AssertFormat(const Regex_<TPattern>& regex, const Ptr<Expression<T>>& expression, const ObjectString<T>& input, const ObjectString<T>& expected)
	{
		auto match = regex.MatchHead(input);
		TEST_ASSERT(match && match->Result().Value() == input);

		auto size = FormatRegexMatch<T>(regex, *match.Obj(), expression, nullptr);
		TEST_ASSERT(size == expected.Length() + 1);
		Array<T> buffer(size + 1);
		buffer[size - 1] = 0;
		buffer[size] = T('!');
		TEST_ASSERT(FormatRegexMatch(regex, *match.Obj(), expression, &buffer[0]) == size);
		TEST_ASSERT(buffer[size - 1] == 0 && buffer[size] == T('!'));
		TEST_ASSERT(ObjectString<T>::CopyFrom(&buffer[0], size - 1) == expected);
		TEST_ASSERT(FormatRegexMatch(regex, *match.Obj(), expression) == expected);
	}

	void FormatCases(const WString& pattern, const WString& replacement, std::initializer_list<Pair<const wchar_t*, const wchar_t*>> rows)
	{
		TEST_CATEGORY(pattern + L" with <" + replacement + L">")
		{
			Regex regex(pattern);
			auto expression = ParseReplacerExpression(replacement);
			for (auto [input, expected] : rows)
			{
				TEST_CASE(WString(input) + L" -> <" + expected + L">")
				{
					AssertFormat(regex, expression, WString(input), WString(expected));
				});
			}
		});
	}

	template<typename T>
	ObjectString<T> Encode(const WString& text)
	{
		if constexpr (std::is_same_v<T, wchar_t>)
		{
			return text;
		}
		else
		{
			return ConvertUtfString<wchar_t, T>(text);
		}
	}

	template<typename TPattern, typename T>
	void AssertEncodingPair(const Regex_<TPattern>& regex)
	{
		auto expression = ParseReplacerExpression(Encode<T>(L"\U0001F680{(<$x;*>)$,}(<$x>)"));
		CheckReplacerExpression(expression);
		AssertFormat(regex, expression, Encode<T>(L"\U0001F600a"), Encode<T>(L"\U0001F680\U0001F600,a\U0001F600"));
	}

	template<typename TPattern>
	void AssertMatchEncodings()
	{
		Regex_<TPattern> regex(Encode<TPattern>(L"(<x>/.)+"));
		AssertEncodingPair<TPattern, wchar_t>(regex);
		AssertEncodingPair<TPattern, char8_t>(regex);
		AssertEncodingPair<TPattern, char16_t>(regex);
		AssertEncodingPair<TPattern, char32_t>(regex);
	}
}
using namespace TestReplacer_TestObjects;

TEST_FILE
{
	const WString anonymous = L"(?/w+)(/+(?/w+))*";
	const WString named = L"(<name>/w+)(/+(<name>/w+))*";
	const WString paired = anonymous + L":" + named;

	TEST_CATEGORY(L"List expansion examples")
	{
		FormatCases(anonymous, L"/[{(<$*>)$,}/]", {
			{L"a+b+c", L"[a,b,c]"},
			{L"a",     L"[a]"},
		});
		FormatCases(named, L"/[{(<$name;*>)$,}/]", {
			{L"a+b+c", L"[a,b,c]"},
			{L"a",     L"[a]"},
		});
		FormatCases(paired, L"/[{(<$*>)-(<$name;*>)$,}/]", {
			{L"a+b+c:d+e", L"[a-d,b-e]"},
			{L"a:d+e",     L"[a-d]"},
			{L"a+b:d",     L"[a-d]"},
		});
	});

	TEST_CATEGORY(L"Captures and empty output")
	{
		FormatCases(paired, L"(<$0>):(<$1>):(<$name>):(<$name;1>):(<$missing>)", {
			{L"a+b:d+e", L"a:b:d:e:"},
			{L"a:d",     L"a::d::"},
		});
		FormatCases(L"(?a)?(<x>b)?c", L"/[{(<$*>)(<$x;*>)$,}/](<$x>)", {
			{L"abc", L"[ab]b"},
			{L"ac",  L"[]"},
			{L"bc",  L"[]b"},
			{L"c",   L"[]"},
		});
		FormatCases(L"(<first>a)?(<second>b)+c", L"(<$first>)-(<$second>)-{(<$second;*>)$,}", {
			{L"bbc", L"-b-b,b"},
			{L"abc", L"a-b-b"},
		});
		FormatCases(anonymous, L"{(<$missing;*>)$,}", {{L"a+b", L""}});
		FormatCases(L"a", L"", {{L"a", L""}});
		FormatCases(L"a", L"/n/$", {{L"a", L"\n$"}});
	});

	TEST_CASE(L"Preserve all code units in a counted literal")
	{
		Regex regex(L"a");
		auto expression = ParseReplacerExpression(WString::CopyFrom(L"a\0b/n", 5));
		AssertFormat(regex, expression, WString(L"a"), WString::CopyFrom(L"a\0b\n", 4));
	});

	TEST_CATEGORY(L"Repeated and nested anchors")
	{
		FormatCases(anonymous, L"{(<$*>)-(<$*>)$,}", {
			{L"a+b", L"a-a,b-b"},
			{L"c",   L"c-c"},
		});
		FormatCases(named, L"{(<$name;*>)-(<$name;*>)$,}", {
			{L"a+b", L"a-a,b-b"},
			{L"c",   L"c-c"},
		});
		FormatCases(paired, L"{(<$*>){(<$name;*>)$/+}$,}", {
			{L"a+b+c:d+e", L"ad+e,bd+e,cd+e"},
			{L"a:d",       L"ad"},
		});
		FormatCases(paired, L"{(<$*>)${(<$name;*>)$/+}}", {
			{L"a+b+c:d+e", L"ad+ebd+ec"},
			{L"a:d",       L"a"},
		});
		FormatCases(anonymous, L"{(<$*>){(<$*>)$-}(<$*>)$,}", {{L"a+b", L"aa-ba,ba-bb"}});
		FormatCases(paired, L"{(<$*>)={(<$*>)(<$name;*>)$,}$/+}", {
			{L"a+b+c:d+e", L"a=ad,be+b=ad,be+c=ad,be"},
		});
		FormatCases(paired, L"{(<$*>)={(<$*>)(<$missing;*>)$,}$/+}", {
			{L"a+b:c", L"a=+b="},
		});
		FormatCases(named, L"{(<$name;*>)$/[{(<$name;*>)$,}/]}", {
			{L"d+e+f", L"d[d,e,f]e[d,e,f]f"},
			{L"d",     L"d"},
		});
		FormatCases(anonymous, L"{(<$*>)}", {{L"a+b", L"ab"}});
		FormatCases(anonymous, L"{(<$*>)$}", {{L"a+b", L"ab"}});
	});

	TEST_CASE(L"Reuse a named reference with two regexes that assign group zero differently")
	{
		auto expression = ParseReplacerExpression<wchar_t>(L"(<$x>)");
		Regex x(L"(<x>a)");
		Regex y(L"(<y>a)");
		AssertFormat(x, expression, WString(L"a"), WString(L"a"));
		AssertFormat(y, expression, WString(L"a"), WString(L""));
	});

	TEST_CATEGORY(L"Pattern and match encodings")
	{
		TEST_CASE(L"wchar_t pattern") { AssertMatchEncodings<wchar_t>(); });
		TEST_CASE(L"char8_t pattern") { AssertMatchEncodings<char8_t>(); });
		TEST_CASE(L"char16_t pattern") { AssertMatchEncodings<char16_t>(); });
		TEST_CASE(L"char32_t pattern") { AssertMatchEncodings<char32_t>(); });
	});
}
