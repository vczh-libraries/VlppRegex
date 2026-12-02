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
	template<typename T>
	ObjectString<T>			FormatRegexMatch(const RegexMatch_<T>& match, const Expression<T>& expression);

/***********************************************************************
Template Instantiations
***********************************************************************/
}

#endif
