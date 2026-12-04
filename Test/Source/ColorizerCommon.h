#include "../../Source/Regex/Regex.h"
#include <initializer_list>

using namespace vl;
using namespace vl::collections;
using namespace vl::regex;

namespace ExtendedLexerTests
{
	enum TokenId : vint
	{
		RawString, Comment, LetterR, Identifier, Number, Punctuation, Quote, Modified,
	};

	inline List<RegexTokenDefinition> Definitions()
	{
		List<RegexTokenDefinition> tokens;
		// Printable ASCII d-chars excluding space, parentheses and backslash, up to 16 per tag.
		tokens.Add({ LR"tag(L?R"(?[!-'*-/[/]-~]{0,16})/()tag", LR"tag(/)(<$0>)")tag" });
		tokens.Add({ L"///*", L"/*//" });
		tokens.Add({ L"R", L"" });
		tokens.Add({ L"[a-zA-Z_]/w*", L"" });
		tokens.Add({ L"/d+", L"" });
		tokens.Add({ L"[!():*//]", L"" });
		tokens.Add({ L"\"", L"" });
		return tokens;
	}

	struct TokenSpan
	{
		vint	start;
		vint	length;
		vint	token;

		bool operator==(const TokenSpan&)const = default;
	};

	struct Callbacks
	{
		List<TokenSpan>		spans;
		List<WString>		completed;
		bool				wholeInput = false;
		vint				expectedStart = 0;

		template<typename T>
		RegexProc_<T> ColorProc()
		{
			RegexProc_<T> proc;
			proc.argument = this;
			proc.colorizeProc = [](void* argument, vint start, vint length, vint token)
			{
				static_cast<Callbacks*>(argument)->spans.Add({ start, length, token });
			};
			return proc;
		}

		RegexProc ExtendProc()
		{
			auto proc = ColorProc<wchar_t>();
			proc.extendProc = [](void* argument, const wchar_t* reading, vint length, bool completeText, RegexProcessingToken& token)
			{
				if (token.token != RawString && token.token != Comment) return;
				auto& log = *static_cast<Callbacks*>(argument);
				TEST_ASSERT(completeText == log.wholeInput && (length == -1) == completeText);
				TEST_ASSERT(token.completeToken && token.interTokenState == nullptr);
				TEST_ASSERT(token.start == log.expectedStart);
				TEST_ASSERT(length == -1 || length >= token.length);
				log.completed.Add(WString::CopyFrom(reading, token.length));
				token.token = Modified;
				if ((length == -1 || token.length < length) && reading[token.length] == L'!') token.length++;
			};
			return proc;
		}

		void AssertSpans(std::initializer_list<TokenSpan> expected)
		{
			TEST_ASSERT(spans.Count() == (vint)expected.size());
			vint i = 0;
			for (auto span : expected) TEST_ASSERT(spans[i++] == span);
			spans.Clear();
		}

		void AssertCompleted(const WString& expected)
		{
			TEST_ASSERT(completed.Count() == 1 && completed[0] == expected);
			completed.Clear();
		}
	};
}

inline void ColorizerProc(void* argument, vint start, vint length, vint token)
{
	vint* colors = (vint*)argument;
	for (vint i = 0; i < length; i++)
	{
		colors[start + i] = token;
	}
}

template<int Size, int Length, typename T>
inline void* AssertColorizer(vint(&actual)[Size], vint(&expect)[Length], RegexLexerColorizer_<T>& colorizer, const T(&input)[Length + 1], bool firstLine)
{
	for (vint i = 0; i < Size; i++)
	{
		actual[i] = -2;
	}
	auto newStateObject = colorizer.Colorize(input, Length);
	for (vint i = 0; i < Length; i++)
	{
		TEST_ASSERT(actual[i] == expect[i]);
	}
	return newStateObject;
}
