/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXREPLACER
#define VCZH_REGEX_REGEXREPLACER

#include "RegexReplacerExpression.h"
#include "../RegexBase.h"

namespace vl::regex::regex_replacer
{
	/// <summary>
	/// Format a match with a replacer.
	/// </summary>
	/// <typeparam name="T">The character type of the match and the replacer.</typeparam>
	/// <typeparam name="TPattern">The character type of the regex pattern.</typeparam>
	/// <param name="regex">The regex that produced the match.</param>
	/// <param name="match">The match as an input.</param>
	/// <param name="expression">The checked replacer expression. Formatting only reads the tree.</param>
	/// <param name="buffer">The buffer to store the result. When it is nullptr, the function only calculates the necessary buffer length. When the buffer is not nullptr, no check will be performed and the function just assumes the buffer size is sufficient.</param>
	/// <returns>The necessary buffer length including the terminal zero.</returns>
	template<typename T, typename TPattern>
	vint					FormatRegexMatch(const Regex_<TPattern>& regex, const RegexMatch_<T>& match, const Ptr<Expression<T>>& expression, T* buffer);

	template<typename T, typename TPattern>
	ObjectString<T>			FormatRegexMatch(const Regex_<TPattern>& regex, const RegexMatch_<T>& match, const Ptr<Expression<T>>& expression);

/***********************************************************************
Template Instantiations
***********************************************************************/

	extern template vint					FormatRegexMatch<wchar_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	extern template vint					FormatRegexMatch<wchar_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	extern template vint					FormatRegexMatch<wchar_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	extern template vint					FormatRegexMatch<wchar_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression, wchar_t* buffer);
	extern template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	extern template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	extern template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);
	extern template ObjectString<wchar_t>	FormatRegexMatch<wchar_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<wchar_t>& match, const Ptr<Expression<wchar_t>>& expression);

	extern template vint					FormatRegexMatch<char8_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	extern template vint					FormatRegexMatch<char8_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	extern template vint					FormatRegexMatch<char8_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	extern template vint					FormatRegexMatch<char8_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression, char8_t* buffer);
	extern template ObjectString<char8_t>	FormatRegexMatch<char8_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	extern template ObjectString<char8_t>	FormatRegexMatch<char8_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	extern template ObjectString<char8_t>	FormatRegexMatch<char8_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);
	extern template ObjectString<char8_t>	FormatRegexMatch<char8_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char8_t>& match, const Ptr<Expression<char8_t>>& expression);

	extern template vint					FormatRegexMatch<char16_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	extern template vint					FormatRegexMatch<char16_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	extern template vint					FormatRegexMatch<char16_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	extern template vint					FormatRegexMatch<char16_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression, char16_t* buffer);
	extern template ObjectString<char16_t>	FormatRegexMatch<char16_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	extern template ObjectString<char16_t>	FormatRegexMatch<char16_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	extern template ObjectString<char16_t>	FormatRegexMatch<char16_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);
	extern template ObjectString<char16_t>	FormatRegexMatch<char16_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char16_t>& match, const Ptr<Expression<char16_t>>& expression);

	extern template vint					FormatRegexMatch<char32_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	extern template vint					FormatRegexMatch<char32_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	extern template vint					FormatRegexMatch<char32_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	extern template vint					FormatRegexMatch<char32_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression, char32_t* buffer);
	extern template ObjectString<char32_t>	FormatRegexMatch<char32_t, wchar_t>(const Regex_<wchar_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	extern template ObjectString<char32_t>	FormatRegexMatch<char32_t, char8_t>(const Regex_<char8_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	extern template ObjectString<char32_t>	FormatRegexMatch<char32_t, char16_t>(const Regex_<char16_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
	extern template ObjectString<char32_t>	FormatRegexMatch<char32_t, char32_t>(const Regex_<char32_t>& regex, const RegexMatch_<char32_t>& match, const Ptr<Expression<char32_t>>& expression);
}

#endif
