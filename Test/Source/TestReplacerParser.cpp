#include "../../Source/Regex/Replacer/RegexReplacerExpression.h"
#include <limits>

using namespace vl;
using namespace vl::regex::regex_replacer;

namespace TestReplacerParser_TestObjects
{
	template<typename TNode>
	Ptr<TNode> As(Ptr<Expression<wchar_t>> expression)
	{
		auto node = expression.Cast<TNode>();
		TEST_ASSERT(node);
		return node;
	}

	template<typename T>
	void AssertSyntaxError(const ObjectString<T>& code, vint position)
	{
		TEST_EXCEPTION(ParseReplacerExpression(code), RegexReplacerException<T>, [&](const RegexReplacerException<T>& e)
		{
			TEST_ASSERT(e.GetCode() == code);
			TEST_ASSERT(e.GetPosition() == position);
		});
	}

	template<typename T>
	void AssertSemanticError(const RegexReplacerException<T>& e)
	{
		TEST_ASSERT(e.GetCode().Length() == 0);
		TEST_ASSERT(e.GetPosition() == -1);
	}

	template<typename T>
	void AssertParseSemanticError(const ObjectString<T>& code)
	{
		TEST_EXCEPTION(ParseReplacerExpression(code), RegexReplacerException<T>, AssertSemanticError<T>);
	}
}
using namespace TestReplacerParser_TestObjects;

TEST_FILE
{
	using Literal = LiteralExpression<wchar_t>;
	using Match = MatchExpression<wchar_t>;
	using Sequence = SequenceExpression<wchar_t>;
	using Expansion = ListExpansionExpression<wchar_t>;
	using Anchor = ListAnchorExpression<wchar_t>;

	TEST_CATEGORY(L"Literal text")
	{
		auto LiteralCase = [](const wchar_t* code, const wchar_t* expected)
		{
			TEST_CASE(WString(L"Literal <") + code + L">")
			{
				TEST_ASSERT(As<Literal>(ParseReplacerExpression<wchar_t>(code))->value == expected);
			});
		};

		LiteralCase(L"", L"");
		LiteralCase(L"plain .+*[]|^!=", L"plain .+*[]|^!=");
		LiteralCase(L"a/n/$b\\t\\rc", L"a\n$b\t\rc");
		LiteralCase(L"/r/n/t", L"\r\n\t");
		LiteralCase(L"\\r\\n\\t", L"\r\n\t");
		LiteralCase(LR"(/\//)", L"\\/");
		LiteralCase(LR"(\\\/)", L"\\/");
		LiteralCase(LR"(/(/)/+/*/?/|/{/}/[/]/</>/^/$/!/=)", L"()+*?|{}[]<>^$!=");
		LiteralCase(LR"(\(\)\+\*\?\|\{\}\[\]\<\>\^\$\!\=)", L"()+*?|{}[]<>^$!=");
	});

	TEST_CATEGORY(L"Capture references")
	{
		auto MatchCase = [](const WString& code, const wchar_t* name, vint index)
		{
			TEST_CASE(code)
			{
				auto node = As<Match>(ParseReplacerExpression(code));
				TEST_ASSERT(node->name == name);
				TEST_ASSERT(node->index == index);
			});
		};

		MatchCase(L"(<$0>)", L"", 0);
		MatchCase(L"(<$0012>)", L"", 12);
		MatchCase(L"(<$_aZ90>)", L"_aZ90", 0);
		MatchCase(L"(<$name;0>)", L"name", 0);
		MatchCase(L"(<$name;23>)", L"name", 23);
		auto maxIndex = std::numeric_limits<vint>::max();
		MatchCase(L"(<$" + itow(maxIndex) + L">)", L"", maxIndex);

		TEST_CASE(L"Adjacent references and maximal literal spans")
		{
			auto root = As<Sequence>(ParseReplacerExpression<wchar_t>(L"ab/$cd(<$0>)(<$x>)ef/ngh"));
			auto references = As<Sequence>(root->left);
			auto first = As<Sequence>(references->left);
			TEST_ASSERT(As<Literal>(first->left)->value == L"ab$cd");
			TEST_ASSERT(As<Match>(first->right)->name == L"");
			TEST_ASSERT(As<Match>(references->right)->name == L"x");
			TEST_ASSERT(As<Literal>(root->right)->value == L"ef\ngh");
		});
	});

	TEST_CATEGORY(L"Expansion scopes")
	{
		TEST_CASE(L"Omitted, empty and nonempty separators")
		{
			auto omitted = As<Expansion>(ParseReplacerExpression<wchar_t>(L"{(<$*>)}"));
			auto empty = As<Expansion>(ParseReplacerExpression<wchar_t>(L"{(<$*>)$}"));
			auto comma = As<Expansion>(ParseReplacerExpression<wchar_t>(L"{(<$name;*>)$,}"));
			TEST_ASSERT(!omitted->separator);
			TEST_ASSERT(As<Literal>(empty->separator)->value == L"");
			TEST_ASSERT(As<Literal>(comma->separator)->value == L",");
			TEST_ASSERT(As<Anchor>(omitted->body)->name == L"");
			TEST_ASSERT(As<Anchor>(comma->body)->name == L"name");
		});

		TEST_CASE(L"Each body owns its distinct names, including after a second check")
		{
			auto root = As<Expansion>(ParseReplacerExpression<wchar_t>(
				L"{(<$*>)(<$*>)(<$x;*>)(<$x;*>)(<$fixed>){(<$y;*>)}${(<$z;*>)}}"));
			auto inner = As<Expansion>(As<Sequence>(root->body)->right);
			auto separator = As<Expansion>(root->separator);
			TEST_ASSERT(root->_anchorNames.Count() == 2);
			TEST_ASSERT(root->_anchorNames.Contains(L""));
			TEST_ASSERT(root->_anchorNames.Contains(L"x"));
			TEST_ASSERT(inner->_anchorNames.Count() == 1 && inner->_anchorNames[0] == L"y");
			TEST_ASSERT(separator->_anchorNames.Count() == 1 && separator->_anchorNames[0] == L"z");

			As<Anchor>(inner->body)->name = L"renamed";
			CheckReplacerExpression<wchar_t>(root);
			TEST_ASSERT(inner->_anchorNames.Count() == 1 && inner->_anchorNames[0] == L"renamed");
			TEST_ASSERT(root->_anchorNames.Count() == 2 && root->_anchorNames.Contains(L"x"));
			TEST_ASSERT(separator->_anchorNames.Count() == 1 && separator->_anchorNames[0] == L"z");
		});
	});

	TEST_CATEGORY(L"Syntax errors and code-unit offsets")
	{
		auto ErrorCase = [](const WString& code, vint position)
		{
			TEST_CASE(code)
			{
				AssertSyntaxError(code, position);
				AssertSyntaxError(wtou8(code), position);
				AssertSyntaxError(wtou16(code), position);
				AssertSyntaxError(wtou32(code), position);
			});
		};

		ErrorCase(L"/d", 1);
		ErrorCase(L"/D", 1);
		ErrorCase(L"\\s", 1);
		ErrorCase(L"/S", 1);
		ErrorCase(L"/l", 1);
		ErrorCase(L"\\L", 1);
		ErrorCase(L"/w", 1);
		ErrorCase(L"/W", 1);
		ErrorCase(L"/.", 1);
		ErrorCase(L"\\q", 1);
		ErrorCase(L"/-", 1);
		ErrorCase(L"text/", 5);
		ErrorCase(L"\\", 1);

		ErrorCase(L"$", 0);
		ErrorCase(L"}", 0);
		ErrorCase(L")", 0);
		ErrorCase(L"<", 0);
		ErrorCase(L">", 0);
		ErrorCase(L"?", 0);
		ErrorCase(L"(", 1);
		ErrorCase(L"(x)", 1);
		ErrorCase(L"(<", 2);
		ErrorCase(L"(<x>)", 2);
		ErrorCase(L"(<$>)", 3);
		ErrorCase(L"(<$-1>)", 3);
		ErrorCase(L"(<$9x>)", 4);
		ErrorCase(L"(<$a-b>)", 4);
		ErrorCase(L"(<$name;>)", 8);
		ErrorCase(L"(<$name;-1>)", 8);
		ErrorCase(L"(<$0", 4);
		ErrorCase(L"(<$0>", 5);
		ErrorCase(L"{(<$*>)", 7);
		ErrorCase(L"{(<$*>)$,", 9);
		ErrorCase(L"{(<$*>)$,$x}", 9);
		auto maxDigits = itow(std::numeric_limits<vint>::max());
		ErrorCase(L"(<$" + maxDigits + L"0>)", 3 + maxDigits.Length());

		TEST_CASE(L"A supplementary character precedes the error")
		{
			AssertSyntaxError(U8String(u8"\U0001F600?"), 4);
			AssertSyntaxError(U16String(u"\U0001F600?"), 2);
			AssertSyntaxError(U32String(U"\U0001F600?"), 1);
			AssertSyntaxError(WString(L"\U0001F600?"), WString(L"\U0001F600").Length());
		});
	});

	TEST_CATEGORY(L"Semantic errors")
	{
		for (auto code : { L"(<$*>)", L"(<$x;*>)", L"{}", L"{text}", L"{(<$0>)}",
			L"{(<$*>)$(<$x;*>)}", L"{{(<$x;*>)}}", L"{text${(<$x;*>)}}" })
		{
			TEST_CASE(code)
			{
				AssertParseSemanticError(WString(code));
				AssertParseSemanticError(wtou8(code));
				AssertParseSemanticError(wtou16(code));
				AssertParseSemanticError(wtou32(code));
			});
		}

		TEST_CASE(L"Check a hand-built tree")
		{
			auto anchor = Ptr(new Anchor);
			auto inner = Ptr(new Expansion);
			inner->body = anchor;
			auto outer = Ptr(new Expansion);
			outer->body = inner;
			TEST_EXCEPTION(CheckReplacerExpression<wchar_t>(anchor), RegexReplacerException<wchar_t>, AssertSemanticError<wchar_t>);
			TEST_EXCEPTION(CheckReplacerExpression<wchar_t>(outer), RegexReplacerException<wchar_t>, AssertSemanticError<wchar_t>);
			outer->body = anchor;
			outer->separator = anchor;
			TEST_EXCEPTION(CheckReplacerExpression<wchar_t>(outer), RegexReplacerException<wchar_t>, AssertSemanticError<wchar_t>);
		});
	});
}
