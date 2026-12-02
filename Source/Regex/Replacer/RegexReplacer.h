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
	/// <typeparam name="T">The character type.</typeparam>
	/// <param name="match">The match as an input.</param>
	/// <param name="expression">The replacer AST as the formatter.</param>
	/// <param name="buffer">The buffer to store the result. When it is nullptr, the function only calculates the necessary buffer length. When the buffer is not nullptr, no check will be performed and the function just assumes the buffer size is sufficient.</param>
	/// <returns>The necessary buffer length including the terminal zero.</returns>
	template<typename T>
	vint					FormatRegexMatch(const RegexMatch_<T>& match, const Expression<T>& expression, T* buffer);

	template<typename T>
	ObjectString<T>			FormatRegexMatch(const RegexMatch_<T>& match, const Expression<T>& expression);

/***********************************************************************
Template Instantiations
***********************************************************************/
}

#endif
