/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXREPLACEREXPRESSION
#define VCZH_REGEX_REGEXREPLACEREXPRESSION

#include <Vlpp.h>

namespace vl::regex::regex_replacer
{
	template<typename T, bool ReadOnly>
	class IReplacerExpressionVisitor;

/***********************************************************************
Regex Replacer AST
***********************************************************************/

	template<typename T>
	class Expression : public Object
	{
	public:
		virtual void			Apply(IReplacerExpressionVisitor<T, false>& visitor) = 0;
		virtual void			Apply(IReplacerExpressionVisitor<T, true>& visitor) const = 0;
	};

	template<typename T>
	class SequenceExpression : public Expression<T>
	{
	public:
		Ptr<Expression<T>>		left;
		Ptr<Expression<T>>		right;

		void Apply(IReplacerExpressionVisitor<T, false>& visitor) override { visitor.Visit(*this); }
		void Apply(IReplacerExpressionVisitor<T, true>& visitor) const override { visitor.Visit(*this); }
	};

	template<typename T>
	class LiteralExpression : public Expression<T>
	{
	public:
		ObjectString<T>			value;		// decoded string literal

		void Apply(IReplacerExpressionVisitor<T, false>& visitor) override { visitor.Visit(*this); }
		void Apply(IReplacerExpressionVisitor<T, true>& visitor) const override { visitor.Visit(*this); }
	};

	template<typename T>
	class MatchExpression : public Expression<T>
	{
	public:
		ObjectString<T>			name;		// capture name, empty for anonymous
		vint					index = 0;	// the index of the captured text in the list

		void Apply(IReplacerExpressionVisitor<T, false>& visitor) override { visitor.Visit(*this); }
		void Apply(IReplacerExpressionVisitor<T, true>& visitor) const override { visitor.Visit(*this); }
	};

	template<typename T>
	class ListExpansionExpression : public Expression<T>
	{
		using NameList = collections::List<ObjectString<T>>;
	public:
		Ptr<Expression<T>>		body;
		Ptr<Expression<T>>		separator;

		NameList				_anchorNames;	// used list anchor names in the body, empty for anonymous, not including list anchors that only exist in nested list expansion expressions

		void Apply(IReplacerExpressionVisitor<T, false>& visitor) override { visitor.Visit(*this); }
		void Apply(IReplacerExpressionVisitor<T, true>& visitor) const override { visitor.Visit(*this); }
	};

	template<typename T>
	class ListAnchorExpression : public Expression<T>
	{
	public:
		ObjectString<T>			name;		// capture name, empty for anonymous

		void Apply(IReplacerExpressionVisitor<T, false>& visitor) override { visitor.Visit(*this); }
		void Apply(IReplacerExpressionVisitor<T, true>& visitor) const override { visitor.Visit(*this); }
	};

/***********************************************************************
Visitor
***********************************************************************/

	template<typename T, bool ReadOnly>
	class IReplacerExpressionVisitor : public Interface
	{
	public:
		template<typename TNode>
		using Node = std::conditional_t<ReadOnly, const TNode, TNode>;

		virtual void			Visit(Node<SequenceExpression<T>>& expression) = 0;
		virtual void			Visit(Node<LiteralExpression<T>>& expression) = 0;
		virtual void			Visit(Node<MatchExpression<T>>& expression) = 0;
		virtual void			Visit(Node<ListExpansionExpression<T>>& expression) = 0;
		virtual void			Visit(Node<ListAnchorExpression<T>>& expression) = 0;
	};

	template<typename T, bool ReadOnly, typename TArgument>
	class ReplacerExpressionAlgorithm : public Object
	{
		using IVisitor = IReplacerExpressionVisitor<T, ReadOnly>;
		template<typename TNode>
		using Node = typename IVisitor::template Node<TNode>;

		class Visitor : public IVisitor
		{
		public:
			ReplacerExpressionAlgorithm&	algorithm;
			TArgument						argument;

			Visitor(ReplacerExpressionAlgorithm& _algorithm, TArgument _argument)
				: algorithm(_algorithm), argument(_argument)
			{
			}

			void Visit(Node<SequenceExpression<T>>& expression) override { algorithm.Apply(expression, argument); }
			void Visit(Node<LiteralExpression<T>>& expression) override { algorithm.Apply(expression, argument); }
			void Visit(Node<MatchExpression<T>>& expression) override { algorithm.Apply(expression, argument); }
			void Visit(Node<ListExpansionExpression<T>>& expression) override { algorithm.Apply(expression, argument); }
			void Visit(Node<ListAnchorExpression<T>>& expression) override { algorithm.Apply(expression, argument); }
		};

	protected:
		virtual void Apply(Node<SequenceExpression<T>>& expression, TArgument argument)
		{
			Invoke(*expression.left.Obj(), argument);
			Invoke(*expression.right.Obj(), argument);
		}

		virtual void			Apply(Node<LiteralExpression<T>>& expression, TArgument argument) = 0;
		virtual void			Apply(Node<MatchExpression<T>>& expression, TArgument argument) = 0;
		virtual void			Apply(Node<ListExpansionExpression<T>>& expression, TArgument argument) = 0;
		virtual void			Apply(Node<ListAnchorExpression<T>>& expression, TArgument argument) = 0;

	public:
		void Invoke(Node<Expression<T>>& expression, TArgument argument)
		{
			Visitor visitor(*this, argument);
			expression.Apply(visitor);
		}
	};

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
	///             <b>Escaping</b> follows the escaping of <see cref="Regex"/>. Both \ and / escape the next character.
	///             Only escapes for literal characters are allowed. For example, /n produces LF and /d is an error.
	///             Outside capture references, an unescaped $ is valid only between an expansion body and its separator.
	///             Escape parentheses, angle brackets, braces, ? and $ to use them as literal text.
	///         </li>
	///         <li>
	///             <b>Capturing</b>:
	///             <ul>
	///                 <li><b>(&lt;$i&gt;)</b>: Copy the i-th captured fragment, counting from 0</li>
	///                 <li><b>(&lt;$name;i&gt;)</b>: Copy the i-th captured fragment in the named group called "name", counting from 0</li>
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
	///     <see cref="LiteralExpression&lt;T&gt;"/> stores the longest possible string literal to improve performance.
	/// </p>
	/// <p>
	///     After parsing the expression, a semantic check is performed automatically, focusing only on list expansion expressions.
	///     This is done by calling <see cref="CheckReplacerExpression&lt;T&gt;"/>.
	///     A semantic error raises <see cref="RegexReplacerException&lt;T&gt;"/> with empty code and position -1.
	///     All AST fields whose names begin with an underscore contain semantic information after a successful check.
	///     If the check fails, their contents are unspecified.
	/// </p>
	/// <p>
	///     A regular replacer Expression&lt;T&gt; guides how to turn a RegexMatch_&lt;T&gt; into a string.
	///     Call <see cref="FormatRegexMatch&lt;T, TPattern&gt;"/> with the match and the regex that produced it. Formatting a checked expression always succeeds.
	///     Here is the rule.
	///     <ul>
	///         <li><b>literal</b>: Copy the literal string to the output.</li>
	///         <li><b>Anonymous capturing</b>: Copy the captured anonymous fragment with the specified index. If the index is out of bounds, the result is empty.</li>
	///         <li><b>Named capturing</b>: Copy the captured fragment in the named group with the specified index, if such name does not exist, or if such index is out of bounds, the result is empty.</li>
	///         <li><b>List Expansion</b>: Repeat the pattern several times, according to the number of captured fragments in list anchors. Separator may apply.</li>
	///     </ul>
	/// </p>
	/// <p>
	///     Here is the rule for list expansion.
	///     Each expansion body must contain at least one list anchor of its own.
	///     No list anchor is allowed in the separator, but it is allowed to use list expansion expressions in the separator.
	///     No list anchor is allowed outside of a list expansion expression.
	///     Multiple list anchors with the same name in one body read the same capture in each iteration.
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
	///     When there are multiple anchor names in the body, the shortest capture list determines the number of iterations.
	///     An input "a+b+c:d+e" with regex "(?/w+)(/+(?/w+))*:(&lt;name&gt;/w+)(/+(&lt;name&gt;/w+))*" captures an anonymous list a,b,c and d,e in the named group "name". The replacer "/[{(&lt;$*&gt;)-(&lt;$name;*&gt;)$,}/]" produces "[a-d,b-e]".
	/// </p>
	/// <p>
	///     If a list expansion expression is used inside another list expansion expression, anchor names in the inner one do not affect the outer one.
	///     Each evaluation of the inner expression starts at its first capture and produces the same string.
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

	extern template Ptr<Expression<wchar_t>>	ParseReplacerExpression<wchar_t>(const ObjectString<wchar_t>& code);
	extern template void					CheckReplacerExpression<wchar_t>(Ptr<Expression<wchar_t>> expression);

	extern template Ptr<Expression<char8_t>>	ParseReplacerExpression<char8_t>(const ObjectString<char8_t>& code);
	extern template void					CheckReplacerExpression<char8_t>(Ptr<Expression<char8_t>> expression);

	extern template Ptr<Expression<char16_t>>	ParseReplacerExpression<char16_t>(const ObjectString<char16_t>& code);
	extern template void					CheckReplacerExpression<char16_t>(Ptr<Expression<char16_t>> expression);

	extern template Ptr<Expression<char32_t>>	ParseReplacerExpression<char32_t>(const ObjectString<char32_t>& code);
	extern template void					CheckReplacerExpression<char32_t>(Ptr<Expression<char32_t>> expression);
}

#endif
