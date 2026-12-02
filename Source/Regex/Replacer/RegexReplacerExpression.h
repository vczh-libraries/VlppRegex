/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXREPLACEREXPRESSION
#define VCZH_REGEX_REGEXREPLACEREXPRESSION

#include <Vlpp.h>

namespace vl::regex::regex_replacer
{

/***********************************************************************
Regex Replacer AST
***********************************************************************/

	template<typename T>
	class Expression : public Object
	{
	};

	template<typename T>
	class SequenceExpression : public Expression<T>
	{
	public:
		Ptr<Expression<T>>		left;
		Ptr<Expression<T>>		right;
	};

	template<typename T>
	class LiteralExpression : public Expression<T>
	{
	public:
		ObjectString<T>			value;		// escaped string literal
	};

	template<typename T>
	class MatchExpression : public Expression<T>
	{
	public:
		ObjectString<T>			name;		// capture name, empty for anonymous
		vint					index = 0;	// the index of the captured text in the list
	};

	template<typename T>
	class ListExpansionExpression : public Expression<T>
	{
		using NameList = collections::List<ObjectString<T>>;
	public:
		Ptr<Expression<T>>		body;
		Ptr<Expression<T>>		separator;

		NameList				_anchorNames;	// used list anchor names in the body, empty for anonymous, not including list anchors that only exist in nested list expansion expressions
	};

	template<typename T>
	class ListAnchorExpression : public Expression<T>
	{
	public:
		ObjectString<T>			name;		// capture name, empty for anonymous
	};
	
/***********************************************************************
Visitor
***********************************************************************/

/***********************************************************************
Helper Functions
***********************************************************************/

	/// <summary>
	/// <p>
	///   Regular Replacer. Here is a brief description of the regular replacer grammar.
	/// </p>
	/// <p>
	///     <ul>
	///         <li>
	///             <b>Escaping</b> Follows the escaping of <see cref="Regex"/>. (both \ and / mean the next character is escaped)
	///             Only escapes for literal characters are allowed. For example, /n produces LF and /d is an error.
	///             Outside capture references, an unescaped $ is valid only between an expansion body and its separator.
	///             Escape parentheses, angle brackets, braces, ? and $ to use them as literal text.
	///         </li>
	///         <li>
	///             <b>Capturing</b>:
	///             <ul>
	///                 <li><b>(&lt;$i&gt;)</b>: Copy the i-th captured fragment, begins from 0</li>
	///                 <li><b>(&lt;$name;i&gt;)</b>: Copy the i-th captured fragment in the named group called "name", begins from 0</li>
	///                 <li><b>(&lt;$name&gt;)</b>: Copy the 1st captured fragment in the named group called "name", aka <b>(&lt;$name;0&gt;)</b></li>
	///             </ul>
	///         </li>
	///         <li>
	///             <b>List Expansion</b>:
	///             <ul>
	///                 <li><b>{expression}</b>: Expand the expression to a list according to list anchors in it, no separator</li>
	///                 <li><b>{expression$separator}</b>: Expand the expression to a list according to list anchors in it, with the specified separator</li>
	///                 <li><b>(&lt;$*&gt;)</b>: List anchor for anonymous capturing</li>
	///                 <li><b>(&lt;$name;*&gt;)</b>: List anchor for capturing in the named group called "name"</li>
	///             </ul>
	///         </li>
	///     </ul>
	/// </p>
	/// <p>
	///     <see cref="LiteralExpression&lt;T&gt;"/> should store a longest possible string literal to improve the performance.
	/// </p>
	/// <p>
	///     After parsing the expression, a semantic check is performed automatically, focusing only on list expansion expressions.
	///     This is done by calling <see cref="CheckReplacerExpression&lt;T&gt;"/>.
	///     A semantic error raises <see cref="RegexReplacerException&lt;T&gt;"/> with empty code and position -1.
	///     All fields in the AST begins with an underscore are filled with semantic information after the check.
	///     If the check fails, there is no guarantee that these fields are untouched, their contents are unpredictable.
	/// </p>
	/// <p>
	///     A regular replacer Expression&lt;T&gt; guides how to turn a RegexMatch_&lt;T&gt; into a string.
	///     This is done by calling <see cref="FormatRegexMatch&lt;T, TPattern&gt;"/> on a match and the regex that produced it, the function never fails.
	///     Here is the rule.
	///     <ul>
	///         <li><b>literal</b>: Copy the literal string to the output.</li>
	///         <li><b>Anonymouse capturing</b>: Copy the captured anonymous fragment with the specified index, if such index is out of bounds, the result is empty.</li>
	///         <li><b>Named capturing</b>: Copy the captured fragment in the named group with the specified index, if such name does not exist, or if such index is out of bounds, the result is empty.</li>
	///         <li><b>List Expansion</b>: Repeat the pattern several times, according to the number of captured fragments in list anchors. Separator may apply.</li>
	///     </ul>
	/// </p>
	/// <p>
	///     Here is the rule for list expansion.
	///     There could be one or more list anchors in the body. Note that zero list anchor is not allowed.
	///     No list anchor is allowed in the separator, but it is allowed to use list expansion expressions in the separator.
	///     No list anchor is allowed outside of the list expension expression.
	///     Multiple list anchors with the same name are allowed in the same list expansion expression.
	/// </p>
	/// <p>
	///     If an anchor name does not exist in the match, it is treated as an empty list.
	/// </p>
	/// <p>
	///     When there is only one anchor name in the body, the list is repeated according to the number of captured fragments in that anchor.
	///     An input "a+b+c" with regex "(?/w+)(/+(?/w+))*" captures an anonymous list a,b,c. The replacer "/[{(&lt;$*&gt;)$,}/]" produces "[a,b,c]".
	///     An input "a+b+c" with regex "(&lt;name&gt;/w+)(/+(&lt;name&gt;/w+))*" captures a,b,c in the named group "name". The replacer "/[{(&lt;$name;*&gt;)$,}/]" produces "[a,b,c]".
	/// </p>
	/// <p>
	///     When there is multiple anchor names in the body, the size is decided by the one with the smallest number.
	///     An input "a+b+c:d+e" with regex "(?/w+)(/+(?/w+))*:(&lt;name&gt;/w+)(/+(&lt;name&gt;/w+))*" captures an anonymous list a,b,c and d,e in the named group "name". The replacer "/[{(&lt;$*&gt;)-(&lt;$name;*&gt;)$,}/]" produces "[a-d,b-e]".
	/// </p>
	/// <p>
	///     If an list expansion expression is used inside another list expension expression, anchor names in the inner one do not affect the outer one.
	///     In such cases, the inner expression will be expanded several times and each time results in the same string.
	/// </p>
	/// </summary>
	/// <typeparam name="T">The character type.</typeparam>
	/// <param name="code">The code to parse</param>
	/// <returns>The parsed AST, <see cref="RegexReplacerException&lt;T&gt;"/> is raised for the first parse or semantic error.</returns>
	template<typename T>
	Ptr<Expression<T>>				ParseReplacerExpression(const ObjectString<T>& code);

	template<typename T>
	void							CheckReplacerExpression(Ptr<Expression<T>> expression);

	template<typename T>
	class RegexReplacerException : public Exception
	{
	public:
		ObjectString<T>				code;
		vint						position;

	public:
		RegexReplacerException(const WString& _message, const ObjectString<T>& _code, vint _position)
			: Exception(_message)
			, code(_code)
			, position(_position)
		{
		}

		const ObjectString<T>& GetCode() const { return code; }
		vint GetPosition() const { return position; }
	};

/***********************************************************************
Template Instantiations
***********************************************************************/
}

#endif
