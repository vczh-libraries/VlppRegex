#include "../../Source/Regex/Regex.h"
#include <VlppOS.h>

#ifdef NDEBUG

using namespace vl;
using namespace vl::collections;
using namespace vl::filesystem;
using namespace vl::regex;

extern WString GetTestResourcePath();

WString ReadGacUISource()
{
	File file = FilePath(GetTestResourcePath()) / L"GacUI.cpp";
	WString input;
	TEST_ASSERT(file.ReadAllTextByBom(input));
	TEST_ASSERT(input.Length() > 0);
	return input;
}

Array<Pair<const wchar_t*, vint>> GetLineRanges(const WString& input)
{
	List<Pair<const wchar_t*, vint>> ranges;
	auto start = input.Buffer();
	auto end = start + input.Length();
	for (auto cursor = start; cursor < end; cursor++)
	{
		if (*cursor == L'\r' || *cursor == L'\n')
		{
			ranges.Add({ start, cursor - start });
			if (*cursor == L'\r' && cursor[1] == L'\n') cursor++;
			start = cursor + 1;
		}
	}
	if (start < end) ranges.Add({ start, end - start });

	Array<Pair<const wchar_t*, vint>> lines;
	CopyFrom(lines, ranges);
	return lines;
}

void PassLineEnding(RegexLexerColorizer& colorizer, const wchar_t* ending)
{
	if (*ending == L'\r') colorizer.Pass(*ending++);
	if (*ending == L'\n') colorizer.Pass(*ending);
}

TEST_FILE
{
	auto FindRows = [](WString* lines, int count, const WString& pattern)
	{
		Regex regex(pattern);
		DateTime dt1 = DateTime::LocalTime();
		for (int i = 0; i < 10000000; i++)
		{
			for (int j = 0; j < count; j++)
			{
				bool result = regex.TestHead(lines[j]);
				TEST_ASSERT(result);
			}
		}
		DateTime dt2 = DateTime::LocalTime();
		vuint64_t ms = dt2.osMilliseconds - dt1.osMilliseconds;
		unittest::UnitTest::PrintMessage(L"Running 10000000 times of Regex::TestHead uses: " + i64tow(ms) + L" milliseconds.", unittest::UnitTest::MessageKind::Info);
	};

	TEST_CASE(L"Test performance")
	{
		WString pattern = L"(\\.*A\\.*B\\.*C|\\.*A\\.*C\\.*B|\\.*B\\.*A\\.*C|\\.*B\\.*C\\.*A|\\.*C\\.*A\\.*B|\\.*C\\.*B\\.*A)";
		WString lines[] =
		{
			L"XAYBZC",
			L"XAYCZB",
			L"XBYAZC",
			L"XBYCZA",
			L"XCYAZB",
			L"XCYBZA",
		};
		FindRows(lines, sizeof(lines) / sizeof(*lines), pattern);
		FindRows(lines, sizeof(lines) / sizeof(*lines), pattern);
	});

	RegexTokenDefinition cppTokens[] =
	{
		// Match a raw-string opener and use its captured delimiter to find the closing quote.
		{ LR"cpp((u8|[LuU])?R"(?[!-'*-/[/]-~]{0,16})/()cpp", LR"cpp(/)(<$0>)")cpp" },
		{ L"///*", L"/*//" },
		{ LR"(////([^/r/n]|/\(/r/n|/r|/n))*)", L"" },
		{ LR"cpp((u8|[LuU])?"([^"/\/r/n]|/\(/r/n|/.))*")cpp", L"" },
		{ LR"cpp((u8|[LuU])?'([^'/\/r/n]|/\(/r/n|/.))+')cpp", L"" },
		{ L"/l/w*", L"" },
		// C++ preprocessing numbers include base prefixes, exponent signs, digit separators and suffixes.
		{ L".?/d(/w|.|'/w|[eEpP][+/-])*", L"" },
		{ L"[ /t/r/n\v\f]+|/\\(/r/n|/r|/n)", L"" },
		// Multi-character operators, alternative punctuators and single punctuation characters.
		{ L"::|->/*?|./*|...|<=>|<<=?|>>=?|/+/+|--|&&|/|/||##|[+*//%&|^!=<>/-]=|"
		  L"<:|:>|<%|%>|%:%:|%:|[(){}/[/];:,.?~!^&|=<>+*//%#/-]", L"" },
	};
	RegexLexer lexer(From(cppTokens));

	constexpr vint passCount = 100;
	TEST_CASE(L"Enumerate C++ tokens in GacUI.cpp " + itow(passCount) + L" times")
	{
		auto input = ReadGacUISource();
		auto tokens = lexer.Parse(input);
		vuint64_t totalMs = 0;
		for (vint pass = 0; pass < passCount; pass++)
		{
			auto enumerator = Ptr(tokens.CreateEnumerator());
			vint tokenCount = 0;
			auto before = DateTime::LocalTime();
			while (enumerator->Next())
			{
				tokenCount++;
			}
			totalMs += DateTime::LocalTime().osMilliseconds - before.osMilliseconds;
			TEST_ASSERT(tokenCount == 703'318);
		}
		unittest::UnitTest::PrintMessage(L"Running RegexTokens on GacUI.cpp uses: " + i64tow(totalMs) + L" milliseconds.", unittest::UnitTest::MessageKind::Info);
	});

	TEST_CASE(L"Colorize GacUI.cpp line by line " + itow(passCount) + L" times")
	{
		RegexProc proc{ .colorizeProc = [](void*, vint, vint, vint) {} };
		{
			WString sample = L"/*a\r\n\r\nb*/\n//c\nx::y";
			auto lines = GetLineRanges(sample);
			const vint starts[] = { 0, 5, 7, 11, 15 };
			const vint lengths[] = { 3, 0, 3, 3, 4 };
			TEST_ASSERT(lines.Count() == 5);
			auto colorizer = lexer.Colorize(proc);
			for (vint i = 0; i < lines.Count(); i++)
			{
				const auto& [start, length] = lines[i];
				TEST_ASSERT(start == sample.Buffer() + starts[i] && length == lengths[i]);
				colorizer.Colorize(start, length);
				TEST_ASSERT(static_cast<bool>(colorizer.GetInternalState().delimiterSearch) == (i < 2));
				PassLineEnding(colorizer, start + length);
			}
			TEST_ASSERT(lines[4].key + lines[4].value == sample.Buffer() + sample.Length());
		}

		auto input = ReadGacUISource();
		auto lines = GetLineRanges(input);
		vuint64_t totalMs = 0;
		for (vint pass = 0; pass < passCount; pass++)
		{
			auto colorizer = lexer.Colorize(proc);
			auto before = DateTime::LocalTime();
			for (const auto& [start, length] : lines)
			{
				colorizer.Colorize(start, length);
				PassLineEnding(colorizer, start + length);
			}
			totalMs += DateTime::LocalTime().osMilliseconds - before.osMilliseconds;
		}
		unittest::UnitTest::PrintMessage(L"Running RegexLexerColorizer on GacUI.cpp uses: " + i64tow(totalMs) + L" milliseconds.", unittest::UnitTest::MessageKind::Info);
	});
}

#endif
