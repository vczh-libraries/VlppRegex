#include "ColorizerCommon.h"

namespace ExtendedLexerTests
{
	template<typename T>
	void AssertColorEncoding(const RegexLexer& lexer, const ObjectString<T>& raw, const ObjectString<T>& comment)
	{
		auto text = raw + ObjectString<T>::FromChar('7') + comment + ObjectString<T>::FromChar('!');
		Array<T> buffer(text.Length());
		memcpy(&buffer[0], text.Buffer(), text.Length() * sizeof(T));
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ColorProc<T>());
		TEST_ASSERT(colorizer.Colorize(&buffer[0], buffer.Count()) == nullptr);
		log.AssertSpans({
			{0, raw.Length(), RawString}, {raw.Length(), 1, Number},
			{raw.Length() + 1, comment.Length(), Comment}, {text.Length() - 1, 1, Punctuation},
		});
	}

	template<typename T>
	void AssertSavedPass(const RegexLexer& lexer, const ObjectString<T>& scalar)
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ColorProc<T>());
		const T suffix[] = { 'A', 'x', '!' };
		auto last = scalar.Length() - 1;
		for (vint i = 0; i < last; i++) colorizer.Pass(scalar[i]);
		auto saved = colorizer.GetInternalState();
		TEST_ASSERT(saved.readingLength == last);

		colorizer.Pass(scalar[last]);
		colorizer.Colorize(suffix, 3);
		log.AssertSpans({ {0, 2, 0}, {2, 1, 1} });

		colorizer.SetInternalState(saved);
		colorizer.Pass(scalar[last]);
		colorizer.Colorize(suffix + 2, 1);
		log.AssertSpans({ {0, 1, 1} });

		auto unrecognized = scalar + ObjectString<T>::FromChar('!');
		colorizer.Colorize(unrecognized.Buffer(), unrecognized.Length());
		log.AssertSpans({ {0, scalar.Length(), -1}, {scalar.Length(), 1, 1} });
	}
}

TEST_FILE
{
	using namespace ExtendedLexerTests;
	auto definitions = Definitions();
	RegexLexer lexer(definitions);

	TEST_CASE(L"The first overlapping postfix leaves the suffix for the DFA")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"@", L"aba" });
		definitions.Add({ L"[ab]+", L"" });
		definitions.Add({ L"!", L"" });
		RegexLexer overlap(definitions);
		Callbacks log;
		auto colorizer = overlap.Colorize(log.ColorProc<wchar_t>());
		RegexLexerColorizer::InternalState initial{ colorizer.GetStartState(), -1, nullptr };
		colorizer.Colorize(L"@aababa!", 8);
		log.AssertSpans({ {0, 5, 0}, {5, 2, 1}, {7, 1, 2} });

		colorizer.SetInternalState(initial);
		colorizer.Colorize(L"@aab", 4);
		log.AssertSpans({ {0, 4, 0} });
		auto saved = colorizer.GetInternalState();
		colorizer.Colorize(L"aba!", 4);
		log.AssertSpans({ {0, 1, 0}, {1, 2, 1}, {3, 1, 2} });
		colorizer.SetInternalState(saved);
		colorizer.Colorize(L"aba!", 4);
		log.AssertSpans({ {0, 1, 0}, {1, 2, 1}, {3, 1, 2} });
	});

	TEST_CASE(L"An empty buffer preserves the pending comment and its callback")
	{
		Callbacks log;
		auto proc = log.ColorProc<wchar_t>();
		proc.extendProc = [](void* argument, const wchar_t* reading, vint, bool, RegexProcessingToken& token)
		{
			if (token.token != Comment) return;
			TEST_ASSERT(token.completeToken);
			static_cast<Callbacks*>(argument)->completed.Add(WString::CopyFrom(reading, token.length));
		};
		auto colorizer = lexer.Colorize(proc);
		colorizer.Colorize(L"/*x", 3);
		log.AssertSpans({ {0, 3, Comment} });
		colorizer.Colorize(nullptr, 0);
		log.AssertSpans({});
		TEST_ASSERT(log.completed.Count() == 0);
		colorizer.Colorize(L"*/7", 3);
		log.AssertCompleted(L"/*x*/");
		log.AssertSpans({ {0, 2, Comment}, {2, 1, Number} });
	});

	TEST_CASE(L"An empty formatted postfix colors just the opener")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"ab", L"(<$missing>)" });
		definitions.Add({ L"!", L"" });
		RegexLexer emptyPostfix(definitions);
		Callbacks log;
		auto colorizer = emptyPostfix.Colorize(log.ColorProc<wchar_t>());
		colorizer.Colorize(L"ab", 2);
		log.AssertSpans({ {0, 2, 0} });
		colorizer.Colorize(L"ab!", 3);
		log.AssertSpans({ {0, 2, 0}, {2, 1, 1} });
	});

	TEST_CASE(L"Exact-length coloring in four input encodings")
	{
		WString raw = L"LR\"x(\U0001F600\n)x\"";
		WString comment = L"/*\n\U0001F600*/";
		AssertColorEncoding(lexer, raw, comment);
		AssertColorEncoding(lexer, wtou8(raw), wtou8(comment));
		AssertColorEncoding(lexer, wtou16(raw), wtou16(comment));
		AssertColorEncoding(lexer, wtou32(raw), wtou32(comment));

		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"\U0001F600A", L"x" });
		definitions.Add({ L"!", {} });
		RegexLexer scalarLexer(definitions);
		AssertSavedPass(scalarLexer, U8String(u8"\U0001F600"));
		AssertSavedPass(scalarLexer, U16String(u"\U0001F600"));
	});

	TEST_CASE(L"Split comment closer with only a color callback")
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ColorProc<wchar_t>());
		TEST_ASSERT(colorizer.Colorize(L"/*text*", 7) == nullptr);
		log.AssertSpans({ {0, 7, Comment} });
		auto state = colorizer.GetInternalState();
		TEST_ASSERT(state.delimiterSearch && !state.tokenText);
		TEST_ASSERT(colorizer.Colorize(L"/7", 2) == nullptr);
		log.AssertSpans({ {0, 1, Comment}, {1, 1, Number} });
	});

	TEST_CASE(L"Whole-input and single-buffer callbacks receive the completed token")
	{
		Callbacks log;
		auto proc = log.ExtendProc();
		WString input = L"R\"x(a)x\"!7";
		List<RegexToken> tokens;
		log.wholeInput = true;
		lexer.Parse(input, proc).ReadToEnd(tokens);
		log.AssertCompleted(L"R\"x(a)x\"");
		TEST_ASSERT(tokens.Count() == 2);
		TEST_ASSERT(tokens[0].token == Modified && tokens[0].start == 0 && tokens[0].length == 9 && tokens[0].completeToken);
		TEST_ASSERT(tokens[1].token == Number && tokens[1].start == 9 && tokens[1].length == 1);
		tokens.Clear();
		lexer.Parse(L"R\"x(body", proc).ReadToEnd(tokens);
		TEST_ASSERT(log.completed.Count() == 0);

		log.wholeInput = false;
		auto colorizer = lexer.Colorize(proc);
		auto start = colorizer.GetInternalState();
		colorizer.Colorize(input.Buffer(), input.Length());
		log.AssertCompleted(L"R\"x(a)x\"");
		log.AssertSpans({ {0, 9, Modified}, {9, 1, Number} });

		colorizer.SetInternalState(start);
		log.expectedStart = 1;
		input = L"7" + input;
		colorizer.Colorize(input.Buffer(), input.Length());
		log.AssertCompleted(L"R\"x(a)x\"");
		log.AssertSpans({ {0, 1, Number}, {1, 9, Modified}, {10, 1, Number} });
	});

	TEST_CASE(L"Restore a split opener and closer after reusing both buffers")
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ExtendProc());
		wchar_t first[] = L"R\"ta";
		wchar_t second[] = L"g(body)ta";
		colorizer.Colorize(first, 4);
		log.AssertSpans({ {0, 4, RawString} });
		colorizer.Colorize(second, 9);
		log.AssertSpans({ {0, 9, RawString} });
		auto saved = colorizer.GetInternalState();
		TEST_ASSERT(saved.delimiterSearch.Value().delimiter == U")tag\"");
		TEST_ASSERT(saved.delimiterSearch.Value().matchedPrefixLength == 3);
		for (auto& c : first) c = L'#';
		for (auto& c : second) c = L'#';
		TEST_ASSERT(colorizer.Colorize(nullptr, 0) == nullptr);
		log.AssertSpans({});
		TEST_ASSERT(log.completed.Count() == 0);

		colorizer.Colorize(L"g\"!7", 4);
		log.AssertCompleted(L"R\"tag(body)tag\"");
		log.AssertSpans({ {0, 3, Modified}, {3, 1, Number} });
		colorizer.SetInternalState(saved);
		colorizer.Colorize(L"X)tag\"7", 7);
		log.AssertCompleted(L"R\"tag(body)taX)tag\"");
		log.AssertSpans({ {0, 6, Modified}, {6, 1, Number} });
		colorizer.SetInternalState(saved);
		colorizer.Colorize(L"g\"!7", 4);
		log.AssertCompleted(L"R\"tag(body)tag\"");
		log.AssertSpans({ {0, 3, Modified}, {3, 1, Number} });
	});

	TEST_CASE(L"An accepting prefix can still grow into the winning opener")
	{
		List<RegexTokenDefinition> alternatives;
		alternatives.Add({ L"(?a|ab)", L"(<$0>)" });
		alternatives.Add({ L"!", L"" });
		RegexLexer alternating(alternatives);
		Callbacks log;
		auto colorizer = alternating.Colorize(log.ColorProc<wchar_t>());
		colorizer.Colorize(L"a", 1);
		log.AssertSpans({ {0, 1, 0} });
		colorizer.Colorize(L"b:ab!", 5);
		log.AssertSpans({ {0, 4, 0}, {4, 1, 1} });
	});

	TEST_CASE(L"Overlapping delimiter prefixes and passed line endings")
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ExtendProc());
		colorizer.Colorize(L"/*a*", 4);
		log.AssertSpans({ {0, 4, Comment} });
		auto saved = colorizer.GetInternalState();
		TEST_ASSERT(saved.delimiterSearch.Value().matchedPrefixLength == 1);
		colorizer.Colorize(L"*/7", 3);
		log.AssertCompleted(L"/*a**/");
		log.AssertSpans({ {0, 2, Modified}, {2, 1, Number} });
		colorizer.SetInternalState(saved);
		colorizer.Pass(L'\r');
		colorizer.Pass(L'\n');
		log.AssertSpans({});
		colorizer.Colorize(L"/b*/7", 5);
		log.AssertCompleted(L"/*a*\r\n/b*/");
		log.AssertSpans({ {0, 4, Modified}, {4, 1, Number} });
		colorizer.SetInternalState(saved);
		colorizer.Pass(L'/');
		log.AssertCompleted(L"/*a*/");
		log.AssertSpans({});
		colorizer.Colorize(L"7", 1);
		log.AssertSpans({ {0, 1, Number} });
	});

	TEST_CASE(L"Restoring the start state discards an unterminated raw string")
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ExtendProc());
		auto start = colorizer.GetInternalState();
		colorizer.Colorize(L"R\"x(body", 8);
		log.AssertSpans({ {0, 8, RawString} });
		colorizer.SetInternalState(start);
		colorizer.Colorize(L"7", 1);
		log.AssertSpans({ {0, 1, Number} });
		TEST_ASSERT(log.completed.Count() == 0);
	});

	TEST_CASE(L"An ordinary callback still colors an accepting final fragment")
	{
		Callbacks log;
		auto proc = log.ColorProc<wchar_t>();
		proc.extendProc = [](void*, const wchar_t*, vint, bool, RegexProcessingToken& token)
		{
			if (token.token == Number) token.token = Modified;
		};
		auto colorizer = lexer.Colorize(proc);
		colorizer.Colorize(L"7", 1);
		log.AssertSpans({ {0, 1, Modified} });
		colorizer.Colorize(L"8R\"x(", 5);
		log.AssertSpans({ {0, 1, Modified}, {1, 4, RawString} });
		colorizer.Colorize(L")x\"", 3);
		log.AssertSpans({ {0, 3, RawString} });
	});

	TEST_CASE(L"Delimiter completion hands off a caller-owned continuation")
	{
		Callbacks log;
		auto proc = log.ColorProc<wchar_t>();
		proc.extendProc = [](void* argument, const wchar_t* reading, vint length, bool completeText, RegexProcessingToken& token)
		{
			TEST_ASSERT(!completeText);
			if (token.interTokenState)
			{
				TEST_ASSERT(token.start == -1 && token.length == -1 && token.token == Modified);
				TEST_ASSERT(token.interTokenState == argument && reading[0] == L'!');
				token.length = 1;
				token.completeToken = true;
				token.interTokenState = nullptr;
			}
			else if (token.token == Comment)
			{
				TEST_ASSERT(token.start == 0 && token.completeToken && token.length == length);
				TEST_ASSERT(WString::CopyFrom(reading, length) == L"/**/");
				token.token = Modified;
				token.completeToken = false;
				token.interTokenState = argument;
			}
		};
		auto colorizer = lexer.Colorize(proc);
		TEST_ASSERT(colorizer.Colorize(L"/*", 2) == nullptr);
		log.AssertSpans({ {0, 2, Comment} });
		TEST_ASSERT(colorizer.Colorize(L"*/", 2) == &log);
		log.AssertSpans({ {0, 2, Modified} });
		TEST_ASSERT(colorizer.Colorize(L"!7", 2) == nullptr);
		log.AssertSpans({ {0, 1, Modified}, {1, 1, Number} });
	});

	TEST_CASE(L"Replay lookahead beyond an opener accepted in a previous buffer")
	{
		List<RegexTokenDefinition> alternatives;
		alternatives.Add({ L"(?a|abbbz)", L"b" });
		alternatives.Add({ L"b+", L"" });
		alternatives.Add({ L"!", L"" });
		RegexLexer alternating(alternatives);
		Callbacks log;
		auto proc = log.ColorProc<wchar_t>();
		proc.extendProc = [](void* argument, const wchar_t* reading, vint, bool, RegexProcessingToken& token)
		{
			if (token.token == 0)
			{
				TEST_ASSERT(token.completeToken && token.start == 0);
				static_cast<Callbacks*>(argument)->completed.Add(WString::CopyFrom(reading, token.length));
			}
		};
		auto colorizer = alternating.Colorize(proc);
		colorizer.Colorize(L"abb", 3);
		log.AssertSpans({ {0, 3, 0} });
		TEST_ASSERT(log.completed.Count() == 0);
		colorizer.Colorize(L"!", 1);
		// The first b closed the extended token. The second b belongs to the ordinary token.
		log.AssertCompleted(L"ab");
		log.AssertSpans({ {0, 1, 2} });
	});

	TEST_CASE(L"A long comment assembled from single-unit Pass calls")
	{
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ExtendProc());
		colorizer.Colorize(L"/*", 2);
		log.AssertSpans({ {0, 2, Comment} });
		Array<wchar_t> body(16384);
		for (vint i = 0; i < body.Count(); i++)
		{
			body[i] = wchar_t(L'a' + i % 26);
			colorizer.Pass(body[i]);
		}
		auto saved = colorizer.GetInternalState();
		for (vint i = 0; i < 2; i++)
		{
			colorizer.SetInternalState(saved);
			colorizer.Colorize(L"*/", 2);
			log.AssertCompleted(L"/*" + WString::CopyFrom(&body[0], body.Count()) + L"*/");
			log.AssertSpans({ {0, 2, Modified} });
		}
	});
}
