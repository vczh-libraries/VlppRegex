/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexReplacer.h"

namespace vl::regex::regex_replacer
{
	using namespace collections;

/***********************************************************************
FormatReplacerExpressionAlgorithm
***********************************************************************/

	template<typename T, typename TPattern>
	class FormatReplacerExpressionAlgorithm : public ReplacerExpressionAlgorithm<T, vint>
	{
		using CaptureList = typename RegexMatch_<T>::CaptureList;

		const Regex_<TPattern>&							regex;
		const RegexMatch_<T>&							match;
		Dictionary<ObjectString<T>, const CaptureList*>	namedCaptures;
		T*												buffer;
		vint											length = 0;

		const CaptureList* GetCaptures(const ObjectString<T>& name)
		{
			if (name.Length() == 0) return &match.Captures();
			vint cached = namedCaptures.Keys().IndexOf(name);
			if (cached != -1) return namedCaptures.Values()[cached];

			vint id;
			if constexpr (std::is_same_v<T, TPattern>)
			{
				id = regex.CaptureNames().IndexOf(name);
			}
			else
			{
				id = regex.CaptureNames().IndexOf(ConvertUtfString<T, TPattern>(name));
			}
			vint group = match.Groups().Keys().IndexOf(id);
			auto captures = group == -1 ? nullptr : &match.Groups().GetByIndex(group);
			namedCaptures.Add(name, captures);
			return captures;
		}

		void Write(const ObjectString<T>& text)
		{
			auto count = text.Length();
			if (buffer)
			{
				for (vint i = 0; i < count; i++)
				{
					buffer[length + i] = text[i];
				}
			}
			length += count;
		}

		void WriteCapture(const ObjectString<T>& name, vint index)
		{
			auto captures = GetCaptures(name);
			if (captures && 0 <= index && index < captures->Count())
			{
				Write(captures->Get(index).Value());
			}
		}

		void Apply(LiteralExpression<T>* expression, vint) override
		{
			Write(expression->value);
		}

		void Apply(MatchExpression<T>* expression, vint) override
		{
			WriteCapture(expression->name, expression->index);
		}

		void Apply(ListExpansionExpression<T>* expression, vint) override
		{
			vint count = -1;
			for (auto&& name : expression->_anchorNames)
			{
				auto captures = GetCaptures(name);
				if (!captures || captures->Count() == 0) return;
				if (count == -1 || captures->Count() < count) count = captures->Count();
			}
			for (vint i = 0; i < count; i++)
			{
				if (i > 0 && expression->separator) this->Invoke(expression->separator, -1);
				this->Invoke(expression->body, i);
			}
		}

		void Apply(ListAnchorExpression<T>* expression, vint index) override
		{
			WriteCapture(expression->name, index);
		}

	public:
		FormatReplacerExpressionAlgorithm(const Regex_<TPattern>& _regex, const RegexMatch_<T>& _match, T* _buffer)
			: regex(_regex)
			, match(_match)
			, buffer(_buffer)
		{
		}

		vint Format(const Ptr<Expression<T>>& expression)
		{
			this->Invoke(expression, -1);
			if (buffer) buffer[length] = 0;
			return length + 1;
		}
	};

/***********************************************************************
FormatRegexMatch
***********************************************************************/

	template<typename T, typename TPattern>
	vint FormatRegexMatch(const Regex_<TPattern>& regex, const RegexMatch_<T>& match, const Ptr<Expression<T>>& expression, T* buffer)
	{
		FormatReplacerExpressionAlgorithm<T, TPattern> formatter(regex, match, buffer);
		return formatter.Format(expression);
	}

	template<typename T, typename TPattern>
	ObjectString<T> FormatRegexMatch(const Regex_<TPattern>& regex, const RegexMatch_<T>& match, const Ptr<Expression<T>>& expression)
	{
		auto bufferSize = FormatRegexMatch<T>(regex, match, expression, nullptr);
		Array<T> buffer(bufferSize);
		buffer[bufferSize - 1] = 0;
		FormatRegexMatch(regex, match, expression, &buffer[0]);
		return ObjectString<T>::CopyFrom(&buffer[0], bufferSize - 1);
	}

/***********************************************************************
Template Instantiations
***********************************************************************/

	template vint					FormatRegexMatch<wchar_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	template vint					FormatRegexMatch<wchar_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	template vint					FormatRegexMatch<wchar_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	template vint					FormatRegexMatch<wchar_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);

	template vint					FormatRegexMatch<char8_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	template vint					FormatRegexMatch<char8_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	template vint					FormatRegexMatch<char8_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	template vint					FormatRegexMatch<char8_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	template ObjectString<char8_t>	FormatRegexMatch<char8_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	template ObjectString<char8_t>	FormatRegexMatch<char8_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	template ObjectString<char8_t>	FormatRegexMatch<char8_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	template ObjectString<char8_t>	FormatRegexMatch<char8_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);

	template vint					FormatRegexMatch<char16_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	template vint					FormatRegexMatch<char16_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	template vint					FormatRegexMatch<char16_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	template vint					FormatRegexMatch<char16_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	template ObjectString<char16_t>	FormatRegexMatch<char16_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	template ObjectString<char16_t>	FormatRegexMatch<char16_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	template ObjectString<char16_t>	FormatRegexMatch<char16_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	template ObjectString<char16_t>	FormatRegexMatch<char16_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);

	template vint					FormatRegexMatch<char32_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	template vint					FormatRegexMatch<char32_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	template vint					FormatRegexMatch<char32_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	template vint					FormatRegexMatch<char32_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	template ObjectString<char32_t>	FormatRegexMatch<char32_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	template ObjectString<char32_t>	FormatRegexMatch<char32_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	template ObjectString<char32_t>	FormatRegexMatch<char32_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	template ObjectString<char32_t>	FormatRegexMatch<char32_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
}
