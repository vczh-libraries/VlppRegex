#include <VlppOS.h>
#include "ColorizerCommon.h"
#include "../../Source/Regex/AST/RegexExpression.h"

namespace ExtendedLexerTests
{
	struct ExpectedToken
	{
		vint			id;
		WString			text;
		bool			complete = true;
	};

	template<typename T>
	void AssertTokens(const RegexLexer_<T>& lexer, const WString& input, std::initializer_list<ExpectedToken> expected, RegexProc proc = {})
	{
		for (bool enumerate : {true, false})
		{
			List<RegexToken> tokens;
			auto parsed = lexer.Parse(input, proc, 42);
			if (enumerate) CopyFrom(tokens, parsed);
			else parsed.ReadToEnd(tokens);
			TEST_ASSERT(tokens.Count() == (vint)expected.size());

			vint i = 0, start = 0, row = 0, column = 0;
			for (const auto& item : expected)
			{
				const auto& token = tokens[i++];
				TEST_ASSERT(token.token == item.id && token.completeToken == item.complete);
				TEST_ASSERT(token.start == start && token.length == item.text.Length());
				TEST_ASSERT(token.codeIndex == 42 && token.reading == input.Buffer() + start);
				TEST_ASSERT(WString::CopyFrom(token.reading, token.length) == item.text);
				TEST_ASSERT(token.rowStart == row && token.columnStart == column);
				for (vint j = 0; j < item.text.Length(); j++)
				{
					if (j + 1 == item.text.Length()) TEST_ASSERT(token.rowEnd == row && token.columnEnd == column);
					if (item.text[j] == L'\n') { row++; column = 0; }
					else column++;
				}
				start += token.length;
			}
			TEST_ASSERT(start == input.Length());
		}
	}

	template<typename T>
	vint WalkOpener(const RegexLexerWalker_<T>& walker, const ObjectString<T>& opener)
	{
		vint state = walker.GetStartState();
		for (vint i = 0; i < opener.Length(); i++) state = walker.WalkDFA(opener[i], state);
		TEST_ASSERT(walker.IsExtendedFinalState(state));
		return state;
	}

	template<typename TDefinition, typename T>
	void AssertScalarPostfix(const RegexLexer_<TDefinition>& lexer, const ObjectString<T>& scalar)
	{
		auto walker = lexer.template Walk<T>();
		vint state = WalkOpener(walker, scalar);
		typename RegexLexerWalker_<T>::ExtendedState search(walker, state, scalar.Buffer(), scalar.Length());

		vint middle = scalar.Length() / 2;
		for (vint i = 0; i < middle; i++)
		{
			TEST_ASSERT(!walker.WalkExtended(scalar[i], state, search));
			TEST_ASSERT(search.matchedPrefixLength == 0);
		}
		// Both bounded probes must preserve the incomplete scalar in this walker.
		TEST_ASSERT(!walker.IsClosedToken(scalar.Buffer(), scalar.Length(), true));
		TEST_ASSERT(walker.IsClosedToken(scalar, false));
		auto copiedWalker = walker;
		auto copiedSearch = search;
		for (vint i = middle; i < scalar.Length(); i++)
		{
			bool last = i + 1 == scalar.Length();
			TEST_ASSERT(walker.WalkExtended(scalar[i], state, search) == last);
			TEST_ASSERT(copiedWalker.WalkExtended(scalar[i], state, copiedSearch) == last);
		}

		auto text = scalar + ObjectString<T>::FromChar('\n') + scalar + ObjectString<T>::FromChar('!');
		vint extendedLength = scalar.Length() * 2 + 1;
		for (bool enumerate : {true, false})
		{
			List<RegexToken_<T>> tokens;
			auto parsed = lexer.Parse(text, {}, 42);
			if (enumerate) CopyFrom(tokens, parsed);
			else parsed.ReadToEnd(tokens);
			TEST_ASSERT(tokens.Count() == 2);
			const auto& extended = tokens[0];
			TEST_ASSERT(extended.token == 0 && extended.completeToken && extended.codeIndex == 42);
			TEST_ASSERT(extended.reading == text.Buffer() && extended.start == 0 && extended.length == extendedLength);
			TEST_ASSERT(extended.rowStart == 0 && extended.columnStart == 0 && extended.rowEnd == 1 && extended.columnEnd == scalar.Length() - 1);
			const auto& next = tokens[1];
			TEST_ASSERT(next.token == 1 && next.completeToken && next.codeIndex == 42);
			TEST_ASSERT(next.reading == text.Buffer() + extendedLength && next.start == extendedLength && next.length == 1);
			TEST_ASSERT(next.rowStart == 1 && next.columnStart == scalar.Length() && next.rowEnd == 1 && next.columnEnd == scalar.Length());
		}
		Callbacks log;
		auto colorizer = lexer.Colorize(log.ColorProc<T>());
		colorizer.Colorize(text.Buffer(), text.Length());
		log.AssertSpans({ {0, extendedLength, 0}, {extendedLength, 1, 1} });
	}

	template<typename T>
	void AssertDefinitionEncoding(const T* pattern, const T* replacer, const T* punctuation)
	{
		List<RegexTokenDefinition_<T>> definitions;
		definitions.Add({ pattern, replacer });
		definitions.Add({ punctuation, {} });
		RegexLexer_<T> lexer(definitions);
		AssertScalarPostfix(lexer, WString(L"\U0001F600"));
		AssertScalarPostfix(lexer, U8String(u8"\U0001F600"));
		AssertScalarPostfix(lexer, U16String(u"\U0001F600"));
		AssertScalarPostfix(lexer, U32String(U"\U0001F600"));
	}

	template<typename T>
	void AssertProbePreservesScalar(const RegexLexer& lexer, const ObjectString<T>& scalar)
	{
		const T openProbe[] = { '7', '7' };
		const T closedProbe[] = { '@', 'x' };
		for (bool extended : {false, true})
		{
			for (bool closed : {false, true})
			{
				auto probe = closed ? closedProbe : openProbe;
				auto walker = lexer.Walk<T>();
				auto state = walker.GetStartState();
				auto last = scalar.Length() - 1;
				for (vint i = 0; i < last; i++) state = walker.WalkDFA(scalar[i], state);
				auto control = walker;
				auto controlState = state;
				TEST_ASSERT(walker.IsClosedToken(probe, 2, extended) == closed);
				if constexpr (std::is_same_v<T, char16_t>)
				{
					const T invalidPair[] = { scalar[0], '!' };
					TEST_ERROR(walker.IsClosedToken(invalidPair, 2, extended));
				}

				vint id, controlId;
				bool final, stopped, controlFinal, controlStopped;
				walker.WalkDFA(scalar[last], state, id, final, stopped);
				control.WalkDFA(scalar[last], controlState, controlId, controlFinal, controlStopped);
				TEST_ASSERT(state == controlState && id == controlId && final == controlFinal && stopped == controlStopped);
				TEST_ASSERT(final && !stopped && id == 0 && walker.IsExtendedFinalState(state));

				typename RegexLexerWalker_<T>::ExtendedState search(walker, state, scalar.Buffer(), scalar.Length());
				TEST_ASSERT(!walker.WalkExtended(T('k'), state, search));
				for (vint i = 0; i < last; i++)
				{
					TEST_ASSERT(!walker.WalkExtended(scalar[i], state, search));
					TEST_ASSERT(search.matchedPrefixLength == 1);
				}
				auto postfixControl = walker;
				auto controlSearch = search;
				TEST_ASSERT(walker.IsClosedToken(probe, 2, extended) == closed);
				TEST_ASSERT(walker.WalkExtended(scalar[last], state, search));
				TEST_ASSERT(postfixControl.WalkExtended(scalar[last], state, controlSearch));
				TEST_ASSERT(search.matchedPrefixLength == controlSearch.matchedPrefixLength);
			}
		}
	}

	template<typename T>
	void AssertIncompleteBeforeScalar(const RegexLexer& lexer, const ObjectString<T>& text, vint scalarLength)
	{
		for (bool enumerate : {true, false})
		{
			List<RegexToken_<T>> tokens;
			auto parsed = lexer.Parse(text);
			if (enumerate) CopyFrom(tokens, parsed);
			else parsed.ReadToEnd(tokens);
			TEST_ASSERT(tokens.Count() == 2);
			TEST_ASSERT(tokens[0].token == 0 && !tokens[0].completeToken);
			TEST_ASSERT(tokens[0].start == 0 && tokens[0].length == 2 && tokens[0].reading == text.Buffer());
			TEST_ASSERT(tokens[1].token == 1 && tokens[1].completeToken);
			TEST_ASSERT(tokens[1].start == 2 && tokens[1].length == scalarLength && tokens[1].reading == text.Buffer() + 2);
		}
	}
}

TEST_FILE
{
	using namespace ExtendedLexerTests;

	TEST_CASE(L"Closed tokens in DFA and extended mode")
	{
		RegexLexer lexer(Definitions());
		auto walker = lexer.Walk();
		auto Check = [&](const wchar_t* input, bool dfa, bool extended)
		{
			auto text = WString::Unmanaged(input);
			Array<wchar_t> buffer(text.Buffer(), text.Length());
			TEST_ASSERT(walker.IsClosedToken(text) == dfa);
			TEST_ASSERT(walker.IsClosedToken(text, false) == dfa);
			TEST_ASSERT(walker.IsClosedToken(text, true) == extended);
			TEST_ASSERT(walker.IsClosedToken(&buffer[0], buffer.Count()) == dfa);
			TEST_ASSERT(walker.IsClosedToken(&buffer[0], static_cast<int>(buffer.Count())) == dfa);
			TEST_ASSERT(walker.IsClosedToken(&buffer[0], buffer.Count(), false) == dfa);
			TEST_ASSERT(walker.IsClosedToken(&buffer[0], buffer.Count(), true) == extended);
		};
		auto empty = WString::Unmanaged(L"");
		TEST_ASSERT(!walker.IsClosedToken(empty));
		TEST_ASSERT(!walker.IsClosedToken(empty, false));
		TEST_ASSERT(!walker.IsClosedToken(empty, true));
		TEST_ASSERT(!walker.IsClosedToken(nullptr, 0, true));
		Check(L"/*", true, false);
		Check(L"/*x*", true, false);
		Check(L"/*x*/", true, true);
		Check(L"/*x*/7", true, true);
		Check(L"7", false, false);
		Check(L"7!", true, true);
		Check(L"@", true, true);

		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"(?a|abbbz)", L"b" });
		definitions.Add({ L"b", {} });
		definitions.Add({ L"!", {} });
		RegexLexer alternatives(definitions);
		auto alternativeWalker = alternatives.Walk();
		const wchar_t lookahead[] = { L'a', L'b', L'b', L'!' };
		TEST_ASSERT(!alternativeWalker.IsClosedToken(lookahead, 3));
		TEST_ASSERT(alternativeWalker.IsClosedToken(lookahead, 4));
		TEST_ASSERT(!alternativeWalker.IsClosedToken(lookahead, 3, true));
		TEST_ASSERT(alternativeWalker.IsClosedToken(lookahead, 4, true));
		AssertTokens(alternatives, L"abb!", { {0, L"ab"}, {1, L"b"}, {2, L"!"} });
		AssertTokens(alternatives, L"abb", { {0, L"ab"}, {1, L"b"} });
	});

	TEST_CASE(L"Only extended accepting states can step a postfix search")
	{
		RegexLexer lexer(Definitions());
		auto walker = lexer.Walk();
		auto state = WalkOpener(walker, WString(L"/*"));
		RegexLexerWalker::ExtendedState search(walker, state, L"/*", 2);
		auto start = walker.GetStartState();
		auto number = walker.WalkDFA(L'7', start);
		TEST_ASSERT(walker.HasExtendedTokens());
		TEST_ASSERT(walker.GetFinalToken(number) == Number);
		TEST_ASSERT(walker.GetFinalToken(-1) == -1 && walker.GetFinalToken(start) == -1);
		TEST_ASSERT(walker.GetFinalToken(1000000) == -1);
		TEST_ASSERT(walker.GetRelatedToken(number) == Number);
		for (vint invalid : {vint(-1), start, number})
		{
			TEST_ASSERT(!walker.IsExtendedFinalState(invalid));
			TEST_ERROR(walker.WalkExtended(L'*', invalid, search));
		}
	});

	TEST_CASE(L"Captured scalar postfixes in every definition and input encoding")
	{
		static_assert(std::is_same_v<RegexLexerWalker::ExtendedState, regex_internal::DelimiterSearch>);
		static_assert(std::is_same_v<RegexLexerWalker_<char8_t>::ExtendedState, RegexLexerWalker::ExtendedState>);
		static_assert(std::is_same_v<RegexLexerWalker_<char16_t>::ExtendedState, RegexLexerWalker::ExtendedState>);
		static_assert(std::is_same_v<RegexLexerWalker_<char32_t>::ExtendedState, RegexLexerWalker::ExtendedState>);
		AssertDefinitionEncoding(L"(?\U0001F600)", L"(<$0>)", L"!");
		AssertDefinitionEncoding(u8"(?\U0001F600)", u8"(<$0>)", u8"!");
		AssertDefinitionEncoding(u"(?\U0001F600)", u"(<$0>)", u"!");
		AssertDefinitionEncoding(U"(?\U0001F600)", U"(<$0>)", U"!");
	});

	TEST_CASE(L"Closed-token probes preserve pending UTF-8 and UTF-16 DFA and postfix walks")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"(?\U0001F600)", L"k(<$0>)" });
		definitions.Add({ L"/d+", {} });
		definitions.Add({ L"@", L"x" });
		RegexLexer lexer(definitions);
		AssertProbePreservesScalar(lexer, U8String(u8"\U0001F600"));
		AssertProbePreservesScalar(lexer, U16String(u"\U0001F600"));
	});

	TEST_CASE(L"Stop at the first overlapping postfix")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"@", L"aba" });
		definitions.Add({ L"[ab]+", L"" });
		definitions.Add({ L"!", L"" });
		RegexLexer lexer(definitions);
		auto walker = lexer.Walk();
		vint state = WalkOpener(walker, WString(L"@"));
		RegexLexerWalker::ExtendedState units(walker, state, L"@", 1);
		WString input = L"@aababa!";
		TEST_ASSERT(!walker.WalkExtended(input[1], state, units));
		auto copy = units;
		TEST_ASSERT(copy.prefixLengths == units.prefixLengths);
		TEST_ASSERT(!walker.WalkExtended(L'b', state, copy));
		TEST_ASSERT(copy.matchedPrefixLength == 2 && units.matchedPrefixLength == 1);
		TEST_ASSERT(walker.WalkExtended(L'a', state, copy));
		for (vint i = 2; i <= 4; i++)
		{
			TEST_ASSERT(walker.WalkExtended(input[i], state, units) == (i == 4));
		}
		vint id;
		bool final, stopped;
		state = walker.GetStartState();
		for (vint i = 5; i < input.Length(); i++)
		{
			walker.WalkDFA(input[i], state, id, final, stopped);
			TEST_ASSERT(final && id == (i == 7 ? 2 : 1));
			TEST_ASSERT(stopped == (i == 7));
		}
		AssertTokens(lexer, L"@aababa!", { {0, L"@aaba"}, {1, L"ba"}, {2, L"!"} });
	});

	TEST_CASE(L"Format the delimiter from the longest accepted opener")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"(?a|ab)", L"(<$0>)" });
		definitions.Add({ L"!", L"" });
		RegexLexer lexer(definitions);
		AssertTokens(lexer, L"ab:ab!", { {0, L"ab:ab"}, {1, L"!"} });

		definitions[0].trailingReplacer = L"(<$missing>)";
		RegexLexer emptyCloser(definitions);
		auto walker = emptyCloser.Walk();
		auto state = WalkOpener(walker, WString(L"ab"));
		RegexLexerWalker::ExtendedState search(walker, state, L"ab", 2);
		TEST_ASSERT(search.delimiter.Length() == 0);
		TEST_ASSERT(walker.IsClosedToken(WString(L"ab"), true));
		TEST_ASSERT(walker.IsClosedToken(WString(L"ab!"), true));
		AssertTokens(emptyCloser, L"ab", { {0, L"ab"} });
		AssertTokens(emptyCloser, L"ab!", { {0, L"ab"}, {1, L"!"} });

		definitions[0].tokenRegex = L"a*";
		RegexLexer emptyToken(definitions);
		AssertTokens(emptyToken, L"b!", { {-1, L"b"}, {1, L"!"} });
	});

	TEST_CASE(L"Pure constructors preserve longest match and definition order")
	{
		List<WString> patterns;
		List<RegexTokenDefinition> definitions;
		for (auto pattern : { L"a", L"ab", L"[a-b]+" })
		{
			patterns.Add(pattern);
			definitions.Add({ pattern, L"" });
		}
		RegexLexer oldLexer(patterns);
		RegexLexer newLexer(definitions);
		stream::MemoryStream stream;
		newLexer.Serialize(stream);
		stream.SeekFromBegin(0);
		RegexLexer loaded(stream);
		for (auto lexer : { &oldLexer, &newLexer, &loaded })
			AssertTokens(*lexer, L"a!ab!aba", { {0, L"a"}, {-1, L"!"}, {1, L"ab"}, {-1, L"!"}, {2, L"aba"} });
	});

	TEST_CASE(L"A nullable opener keeps its own definition index")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"!", L"" });
		definitions.Add({ L"a*", L"x" });
		RegexLexer lexer(definitions);
		auto walker = lexer.Walk();
		TEST_ASSERT(walker.IsExtendedFinalState(walker.GetStartState()));
		TEST_ASSERT(!walker.IsClosedToken(WString::Unmanaged(L""), true));
		TEST_ASSERT(!walker.IsClosedToken(WString::Unmanaged(L":"), true));
		TEST_ASSERT(walker.IsClosedToken(WString::Unmanaged(L":x"), true));
		WString input = L":x!";
		auto enumerator = Ptr(lexer.Parse(input).CreateEnumerator());
		TEST_ASSERT(enumerator->Next());
		TEST_ASSERT(enumerator->Current().token == 1 && enumerator->Current().length == 2);
		AssertTokens(lexer, L":x!", { {1, L":x"}, {0, L"!"} });
	});

	TEST_CASE(L"Whole-input matching resolves incomplete openers before punctuation and at EOF")
	{
		for (WString postfix : { L"", L"end" })
		{
			List<RegexTokenDefinition> definitions;
			definitions.Add({ L"ABC", postfix });
			definitions.Add({ L"!", {} });
			RegexLexer lexer(definitions);
			vint incompleteCalls = 0;
			RegexProc proc;
			proc.argument = &incompleteCalls;
			proc.extendProc = [](void* argument, const wchar_t*, vint length, bool completeText, RegexProcessingToken& token)
			{
				if (token.token != 0) return;
				TEST_ASSERT(length == -1 && completeText && token.interTokenState == nullptr);
				TEST_ASSERT(token.start == 0 && token.length == 2 && !token.completeToken);
				++*static_cast<vint*>(argument);
			};
			vint callsPerInput = postfix.Length() == 0 ? 2 : 0;
			AssertTokens(lexer, L"AB", { {0, L"AB", false} }, proc);
			TEST_ASSERT(incompleteCalls == callsPerInput);
			AssertTokens(lexer, L"AB!", { {0, L"AB", false}, {1, L"!"} }, proc);
			TEST_ASSERT(incompleteCalls == 2 * callsPerInput);
		}

		List<WString> numbers;
		numbers.Add(L"/d+");
		AssertTokens(RegexLexer(numbers), L"7", { {0, L"7"} });

		List<WString> patterns;
		patterns.Add(L"ABC");
		patterns.Add(L"\U0001F600");
		RegexLexer lexer(patterns);
		auto walker = lexer.Walk();
		auto prefix = walker.WalkDFA(L'A', walker.GetStartState());
		TEST_ASSERT(!walker.HasExtendedTokens() && walker.GetFinalToken(prefix) == -1 && walker.GetRelatedToken(prefix) == 0);
		AssertIncompleteBeforeScalar(lexer, U8String(u8"AB\U0001F600"), 4);
		AssertIncompleteBeforeScalar(lexer, U16String(u"AB\U0001F600"), 2);
	});

	TEST_CASE(L"A captured scalar supplies the UTF-8 delimiter and the error width")
	{
		List<RegexTokenDefinition_<char32_t>> definitions;
		definitions.Add({ U"(?\U0001F600)", U"(<$0>)" });
		definitions.Add({ U"/d+", U"" });
		RegexLexer_<char32_t> lexer(definitions);
		U8String input = u8"\U0001F600:\U0001F6007\U0001F6008";
		List<RegexToken_<char8_t>> tokens;
		lexer.Parse(input).ReadToEnd(tokens);
		TEST_ASSERT(tokens.Count() == 4);
		const TokenSpan expected[] = { {0, 9, 0}, {9, 1, 1}, {10, 4, -1}, {14, 1, 1} };
		for (vint i = 0; i < tokens.Count(); i++)
		{
			auto item = expected[i];
			TEST_ASSERT(tokens[i].start == item.start && tokens[i].length == item.length && tokens[i].token == item.token);
			TEST_ASSERT(tokens[i].completeToken && tokens[i].columnEnd == item.start + item.length - 1);
		}
	});

	TEST_CASE(L"Validate opener extensions and parse replacers at construction")
	{
		List<RegexTokenDefinition> definitions;
		definitions.Add({ L"(?a)", L"" });
		auto CheckRegexError = [&](const regex_internal::RegexException& e)
		{
			TEST_ASSERT(e.GetCode() == wtou32(definitions[0].tokenRegex));
		};
		TEST_EXCEPTION(RegexLexer{definitions}, regex_internal::RegexException, CheckRegexError);
		definitions[0] = { L"a(=b)", L"end" };
		TEST_EXCEPTION(RegexLexer{definitions}, regex_internal::RegexException, CheckRegexError);
		definitions[0] = { L"a", L"(" };
		TEST_EXCEPTION(RegexLexer{definitions}, regex_replacer::RegexReplacerException<wchar_t>, [](const auto& e)
		{
			TEST_ASSERT(e.GetCode() == L"(" && e.GetPosition() == 1);
		});
	});

	TEST_CATEGORY(L"Lexer tokens with trailing delimiters")
	{
		auto definitions = Definitions();
		RegexLexer lexer(definitions);

		TEST_CASE(L"Raw strings, multiline bodies and adjacent delimiters")
		{
			AssertTokens(lexer, L"R\"()\"LR\"a+(x)a\")a+\"7", {
				{RawString, L"R\"()\""}, {RawString, L"LR\"a+(x)a\")a+\""}, {Number, L"7"},
			});
			AssertTokens(lexer, L"R\"a(\r\nx)a\"R\"a(y)a\"id", {
				{RawString, L"R\"a(\r\nx)a\""}, {RawString, L"R\"a(y)a\""}, {Identifier, L"id"},
			});
			AssertTokens(lexer, L"/**/!", { {Comment, L"/**/"}, {Punctuation, L"!"} });
		});

		TEST_CASE(L"Failure at a complete opener consumes just its first scalar")
		{
			AssertTokens(lexer, L"R\"x(body", {
				{-1, L"R"}, {Quote, L"\""}, {Identifier, L"x"}, {Punctuation, L"("}, {Identifier, L"body"},
			});
			AssertTokens(lexer, L"/*x", { {-1, L"/"}, {Punctuation, L"*"}, {Identifier, L"x"} });
			AssertTokens(lexer, L"/*/", { {-1, L"/"}, {Punctuation, L"*"}, {Punctuation, L"/"} });
		});

		TEST_CASE(L"Lookahead retains callback edits for copied cursors and discard predicates")
		{
			WString input = L"??\n/*x*/!7";
			struct Context
			{
				const wchar_t* start;
				vint comments = 0;
			} context{ input.Buffer() };
			RegexProc proc;
			proc.argument = &context;
			proc.extendProc = [](void* argument, const wchar_t* reading, vint length, bool completeText, RegexProcessingToken& token)
			{
				auto& context = *static_cast<Context*>(argument);
				TEST_ASSERT(reading == context.start + token.start);
				TEST_ASSERT(length == -1 && completeText && !token.interTokenState);
				if (token.token != Comment) return;
				TEST_ASSERT(token.start == 3 && token.length == 5 && token.completeToken);
				TEST_ASSERT(reading[token.length] == L'!');
				context.comments++;
				token.token = Modified;
				token.length++;
				token.completeToken = false;
			};

			auto enumerator = Ptr(lexer.Parse(input, proc, 42).CreateCursor());
			TEST_ASSERT(enumerator->Next() && context.comments == 1);
			const auto& error = enumerator->Current();
			TEST_ASSERT(error.token == -1 && error.length == 3 && error.reading == input.Buffer());
			TEST_ASSERT(error.rowEnd == 0 && error.columnEnd == 2);
			auto copy = Ptr(enumerator->Copy());
			TEST_ASSERT(copy->Index() == 0 && copy->Current() == error);
			TEST_ASSERT(copy->Current().rowEnd == 0 && copy->Current().columnEnd == 2);
			for (auto reader : { enumerator.Obj(), copy.Obj() })
			{
				TEST_ASSERT(reader->Next() && reader->Index() == 1);
				const auto& comment = reader->Current();
				TEST_ASSERT(comment.token == Modified && !comment.completeToken && comment.codeIndex == 42);
				TEST_ASSERT(comment.start == 3 && comment.length == 6 && comment.reading == input.Buffer() + 3);
				TEST_ASSERT(comment.rowStart == 1 && comment.columnStart == 0 && comment.rowEnd == 1 && comment.columnEnd == 5);
				TEST_ASSERT(reader->Next() && reader->Current().token == Number && reader->Current().start == 9);
				TEST_ASSERT(reader->Index() == 2 && reader->Current().rowStart == 1 && reader->Current().columnStart == 6);
				TEST_ASSERT(!reader->Next() && !reader->Next());
				TEST_ASSERT(context.comments == 1);
			}
			TEST_ASSERT(context.comments == 1);

			List<RegexToken> kept;
			lexer.Parse(input, proc, 42).ReadToEnd(kept, [](vint id) { return id == Modified; });
			TEST_ASSERT(context.comments == 2 && kept.Count() == 2);
			TEST_ASSERT(kept[0].token == -1 && kept[0].length == 3);
			TEST_ASSERT(kept[1].token == Number && kept[1].start == 9 && kept[1].reading == input.Buffer() + 9);
		});

		TEST_CASE(L"Walker accepts both openers and each parse uses its own tag")
		{
			auto walker = lexer.Walk();
			for (WString opener : { L"R\"x(", L"R\"y(" })
			{
				vint state = walker.GetStartState(), id = -1;
				bool final = false, stopped = false;
				for (vint i = 0; i < opener.Length(); i++) walker.WalkDFA(opener[i], state, id, final, stopped);
				TEST_ASSERT(final && !stopped && id == RawString);
				TEST_ASSERT(walker.IsClosedToken(opener));
			}
			auto x = WalkOpener(walker, WString(L"R\"x("));
			auto y = WalkOpener(walker, WString(L"R\"y("));
			TEST_ASSERT(x == y);
			RegexLexerWalker::ExtendedState searchX(walker, x, L"R\"x(", 4);
			RegexLexerWalker::ExtendedState searchY(walker, x, L"R\"y(", 4);
			WString first = L")x\"", second = L")y\"";
			for (vint i = 0; i < first.Length(); i++)
			{
				TEST_ASSERT(walker.WalkExtended(first[i], x, searchX) == (i + 1 == first.Length()));
				TEST_ASSERT(!walker.WalkExtended(first[i], y, searchY));
			}
			for (vint i = 0; i < second.Length(); i++)
			{
				TEST_ASSERT(walker.WalkExtended(second[i], y, searchY) == (i + 1 == second.Length()));
			}
			AssertTokens(lexer, L"R\"x(a)x\"R\"y(b)x\")y\"", {
				{RawString, L"R\"x(a)x\""}, {RawString, L"R\"y(b)x\")y\""},
			});
		});

		TEST_CASE(L"Serialize and reload ordinary, captured and constant delimiters")
		{
			stream::MemoryStream stream;
			lexer.Serialize(stream);
			stream.SeekFromBegin(0);
			RegexLexer_<char8_t> loaded(stream);
			auto Check = [&](const auto& tested)
			{
				AssertTokens(tested, L"id!R\"x(a)x\"R\"y(b)y\"/*\n*/7", {
					{Identifier, L"id"}, {Punctuation, L"!"}, {RawString, L"R\"x(a)x\""}, {RawString, L"R\"y(b)y\""},
					{Comment, L"/*\n*/"}, {Number, L"7"},
				});
			};
			Check(lexer);
			Check(loaded);
		});
	});
}
