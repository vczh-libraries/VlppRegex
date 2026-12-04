/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexReplacerExpression.h"
#include "../AST/RegexExpression.h"
#include <limits>

namespace vl::regex::regex_replacer
{
	using namespace collections;

/***********************************************************************
ReplacerExpressionParser
***********************************************************************/

	template<typename T>
	class ReplacerExpressionParser
	{
		const ObjectString<T>&	code;
		const T*				input;
		const T*				end;

		[[noreturn]] void SyntaxError(const WString& message) const
		{
			throw RegexReplacerException<T>(message, code, input - code.Buffer());
		}

		bool Consume(T c)
		{
			if (*input != c) return false;
			input++;
			return true;
		}

		void Expect(T c)
		{
			if (!Consume(c))
			{
				SyntaxError(L"Expected '" + WString::FromChar((wchar_t)c) + L"'.");
			}
		}

		static bool IsNameStart(T c)
		{
			return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') || c == '_';
		}

		static bool IsDigit(T c)
		{
			return '0' <= c && c <= '9';
		}

		vint ParseIndex()
		{
			if (!IsDigit(*input))
			{
				SyntaxError(L"Expected a capture index or '*'.");
			}
			vint index = 0;
			while (IsDigit(*input))
			{
				vint digit = *input - '0';
				if (index > (std::numeric_limits<vint>::max() - digit) / 10)
				{
					SyntaxError(L"Capture index is too large.");
				}
				index = index * 10 + digit;
				input++;
			}
			return index;
		}

		Ptr<Expression<T>> ParseCapture()
		{
			Expect('<');
			Expect('$');
			ObjectString<T> name;
			if (IsNameStart(*input))
			{
				auto start = input++;
				while (IsNameStart(*input) || IsDigit(*input)) input++;
				name = ObjectString<T>::CopyFrom(start, input - start);
			}

			bool anchor = false;
			vint index = 0;
			if (name.Length() == 0 || Consume(';'))
			{
				anchor = Consume('*');
				if (!anchor) index = ParseIndex();
			}
			Expect('>');
			Expect(')');

			if (anchor)
			{
				auto expression = Ptr(new ListAnchorExpression<T>);
				expression->name = name;
				return expression;
			}
			auto expression = Ptr(new MatchExpression<T>);
			expression->name = name;
			expression->index = index;
			return expression;
		}

		static bool IsLiteral(T c)
		{
			switch (c)
			{
			case '(': case ')': case '<': case '>': case '{': case '}': case '?': case '$':
				return false;
			default:
				return true;
			}
		}

		Ptr<Expression<T>> ParseLiteral()
		{
			auto start = input;
			auto span = input;
			List<T> decoded;
			while (input != end && IsLiteral(*input))
			{
				if (*input == '/' || *input == '\\')
				{
					CopyFrom(decoded, span, input, true);
					input++;
					char32_t literal;
					if (!regex_internal::TryDecodeRegexLiteralEscape(static_cast<char32_t>(*input), literal))
					{
						SyntaxError(L"Expected a literal escape.");
					}
					decoded.Add((T)literal);
					span = ++input;
				}
				else
				{
					input++;
				}
			}
			if (input == start)
			{
				SyntaxError(L"Escape this character to use it as literal text.");
			}

			auto expression = Ptr(new LiteralExpression<T>);
			if (decoded.Count() == 0)
			{
				expression->value = ObjectString<T>::CopyFrom(start, input - start);
			}
			else
			{
				CopyFrom(decoded, span, input, true);
				expression->value = ObjectString<T>::CopyFrom(&decoded[0], decoded.Count());
			}
			return expression;
		}

		Ptr<Expression<T>> ParseSequence()
		{
			Ptr<Expression<T>> expression;
			while (input != end && *input != '$' && *input != '}')
			{
				Ptr<Expression<T>> item;
				if (Consume('('))
				{
					item = ParseCapture();
				}
				else if (Consume('{'))
				{
					auto expansion = Ptr(new ListExpansionExpression<T>);
					expansion->body = ParseSequence();
					if (Consume('$')) expansion->separator = ParseSequence();
					Expect('}');
					item = expansion;
				}
				else
				{
					item = ParseLiteral();
				}

				if (expression)
				{
					auto sequence = Ptr(new SequenceExpression<T>);
					sequence->left = expression;
					sequence->right = item;
					expression = sequence;
				}
				else
				{
					expression = item;
				}
			}
			if (!expression) return Ptr(new LiteralExpression<T>);
			return expression;
		}

	public:
		ReplacerExpressionParser(const ObjectString<T>& _code)
			: code(_code)
			, input(code.Buffer())
			, end(input + code.Length())
		{
		}

		Ptr<Expression<T>> Parse()
		{
			auto expression = ParseSequence();
			if (input != end)
			{
				SyntaxError(L"Unexpected expansion delimiter.");
			}
			return expression;
		}
	};

/***********************************************************************
CheckReplacerExpressionAlgorithm
***********************************************************************/

	template<typename T>
	class CheckReplacerExpressionAlgorithm : public ReplacerExpressionAlgorithm<T, List<ObjectString<T>>*>
	{
		using Names = List<ObjectString<T>>;

		void Apply(LiteralExpression<T>*, Names*) override {}
		void Apply(MatchExpression<T>*, Names*) override {}

		void Apply(ListExpansionExpression<T>* expression, Names*) override
		{
			auto& names = expression->_anchorNames;
			names.Clear();
			if (expression->body) this->Invoke(expression->body, &names);
			if (names.Count() == 0)
			{
				throw RegexReplacerException<T>(L"An expansion body needs at least one list anchor.", {}, -1);
			}
			if (expression->separator) this->Invoke(expression->separator, nullptr);
		}

		void Apply(ListAnchorExpression<T>* expression, Names* names) override
		{
			if (!names)
			{
				throw RegexReplacerException<T>(L"A list anchor must occur in an expansion body.", {}, -1);
			}
			if (!names->Contains(expression->name)) names->Add(expression->name);
		}
	};

/***********************************************************************
Helper Functions
***********************************************************************/

	template<typename T>
	Ptr<Expression<T>> ParseReplacerExpression(const ObjectString<T>& code)
	{
		auto expression = ReplacerExpressionParser<T>(code).Parse();
		CheckReplacerExpression(expression);
		return expression;
	}

	template<typename T>
	void CheckReplacerExpression(Ptr<Expression<T>> expression)
	{
		CheckReplacerExpressionAlgorithm<T> checker;
		checker.Invoke(expression, nullptr);
	}

/***********************************************************************
Template Instantiation
***********************************************************************/

	template Ptr<Expression<wchar_t>>	ParseReplacerExpression<wchar_t>(const ObjectString<wchar_t>& code);
	template void						CheckReplacerExpression<wchar_t>(Ptr<Expression<wchar_t>> expression);

	template Ptr<Expression<char8_t>>	ParseReplacerExpression<char8_t>(const ObjectString<char8_t>& code);
	template void						CheckReplacerExpression<char8_t>(Ptr<Expression<char8_t>> expression);

	template Ptr<Expression<char16_t>>	ParseReplacerExpression<char16_t>(const ObjectString<char16_t>& code);
	template void						CheckReplacerExpression<char16_t>(Ptr<Expression<char16_t>> expression);

	template Ptr<Expression<char32_t>>	ParseReplacerExpression<char32_t>(const ObjectString<char32_t>& code);
	template void						CheckReplacerExpression<char32_t>(Ptr<Expression<char32_t>> expression);
}
