/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXLEXERWALKER
#define VCZH_REGEX_REGEXLEXERWALKER

#include "RegexTokens.h"

namespace vl
{
	namespace regex_internal
	{
		template<typename T>
		struct DelimiterSearch
		{
			vint									tokenId;
			ObjectString<T>							delimiter;
			Ptr<const collections::Array<vint>>		prefixLengths;
			vint									matchedPrefixLength = 0;

			DelimiterSearch(vint id, const ObjectString<T>& text);
			// Returns the number of units through the first delimiter, or -1 to continue in the next buffer.
			vint									Read(const T* input, vint length);
		};
	}

	namespace regex
	{
		template<typename T>
		class RegexLexerColorizer_;

/***********************************************************************
RegexLexerWalker
***********************************************************************/

		/// <summary>A lexer walker. Walk the DFA to recognize an opener, then step its formatted postfix search for an extended token.</summary>
		/// <typeparam name="T">The encoded code-unit type accepted by <see cref="WalkDFA"/> and range-based APIs.</typeparam>
		/// <example><![CDATA[
		/// int main()
		/// {
		///     List<WString> tokenDefs;
		///     tokenDefs.Add(L"/d+./d+");
		///     tokenDefs.Add(L"/d+");
		///     tokenDefs.Add(L"/w+");
		///     tokenDefs.Add(L"/s+");
		///
		///     RegexLexer lexer(tokenDefs);
		///     auto walker = lexer.Walk<char8_t>();
		///
		///     U8String input = u8"This \U0002605A book costs 2.5. That book costs 2.";
		///     const char8_t* reading = input.Buffer();
		///
		///     const char8_t* tokenBegin = reading;
		///     const char8_t* tokenEnd = nullptr;
		///     vint tokenId = -1;
		///
		///     vint state = walker.GetStartState();
		///     while (*reading)
		///     {
		///         vint token = -1;
		///         bool finalState = false;
		///         bool previousTokenStop = false;
		///         walker.WalkDFA(*reading++, state, token, finalState, previousTokenStop);
		///
		///         if (previousTokenStop || !*reading)
		///         {
		///             if (tokenEnd)
		///             {
		///                 if (tokenBegin == tokenEnd)
		///                 {
		///                     Console::WriteLine(L"Recognized token: " + itow(tokenId) + L": <" + u8tow(U8String::FromChar(*tokenBegin)) + L">");
		///                     tokenBegin = reading;
		///                     tokenEnd = nullptr;
		///                     tokenId = -1;
		///                     state = walker.GetStartState();
		///                 }
		///                 else
		///                 {
		///                     Console::WriteLine(L"Recognized token: " + itow(tokenId) + L": <" + u8tow(U8String::CopyFrom(tokenBegin, tokenEnd - tokenBegin)) + L">");
		///                     tokenBegin = reading = tokenEnd;
		///                     tokenEnd = nullptr;
		///                     tokenId = -1;
		///                     state = walker.GetStartState();
		///                 }
		///             }
		///             else
		///             {
		///                 Console::WriteLine(L"Unrecognized character: <" + u8tow(U8String::CopyFrom(tokenBegin, reading - tokenBegin)) + L">");
		///                 tokenBegin = reading;
		///                 state = walker.GetStartState();
		///             }
		///         }
		///         else if (finalState)
		///         {
		///             tokenEnd = reading;
		///             tokenId = token;
		///         }
		///     }
		/// }
		/// ]]></example>
		template<typename T>
		class RegexLexerWalker_ : public Object
		{
			template<typename U> friend class RegexLexer_;
			template<typename U> friend class RegexLexerColorizer_;
			template<typename U> friend class RegexTokenEnumerator;
		public:
			using ExtendedState = regex_internal::DelimiterSearch<char32_t>;

		protected:
			enum class OpenerStatus { Pending, Complete, OrdinaryFragment };

			struct OpenerState
			{
				vint								currentState = -1;
				vint								lastFinalState = -1;
				vint								lastFinalLength = 0;
			};

			RegexLexerDefinitionRef					definition;
			mutable T								readingBuffer[6] = {};
			mutable vint							readingLength = 0;

			/// <summary>Return the number of buffered input units when a scalar is complete, or zero while it is incomplete.</summary>
			vint									ReadInput(T input, char32_t& scalar)const;
			static vint								ReadInput(T input, char32_t& scalar, T(&readingBuffer)[6], vint& readingLength);
			static vint								ReadScalar(const T* input, vint length, char32_t& scalar);
			void									WalkScalarDFA(char32_t input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const;

			OpenerStatus							ScanOpener(const T* input, vint length, vint previousLength, OpenerState& opener)const;
			vint									FindPostfix(const T* input, vint length, vint state, ExtendedState& searchingState)const;
			// Recognize one token in a nonempty, zero-terminated suffix. Return true if extendProc may process it.
			bool									ReadToken(const T* input, vint length, RegexProcessingToken& token)const;

			RegexLexerWalker_(const RegexLexerDefinitionRef& _definition);
		public:
			RegexLexerWalker_(const RegexLexerWalker_<T>& walker);
			~RegexLexerWalker_() = default;

			/// <summary>Get the start DFA state number, which represents the correct state before parsing any input.</summary>
			/// <returns>The DFA state number.</returns>
			/// <remarks>When calling <see cref="WalkDFA"/> for the first encoded code unit, the return value should be passed to the second parameter.</remarks>
			vint										GetStartState()const;
			/// <summary>Test if this state can only lead to the end of one kind of token.</summary>
			/// <returns>Returns the token index if this state can only lead to the end of one kind of token. Returns -1 if not.</returns>
			/// <param name="state">The DFA state number.</param>
			vint										GetRelatedToken(vint state)const;
			bool										HasExtendedTokens()const;
			vint										GetFinalToken(vint state)const;
			/// <summary>Step forward by one encoded code unit.</summary>
			/// <param name="input">One encoded code unit of <typeparamref name="T"/>.</param>
			/// <param name="state">The current state. Returns the new current state when this function returns.</param>
			/// <param name="token">Returns the token index at the end of the token.</param>
			/// <param name="finalState">Returns true if it reach the end of the token.</param>
			/// <param name="previousTokenStop">Returns true if the previous Unicode scalar is the end of the token.</param>
			/// <remarks>
			/// <p>
			/// The "finalState" argument is important.
			/// When "previousTokenStop" becomes true,
			/// it tells you that this character can no longer form a token with previous consumed characters.
			/// But it does not mean that the recognized token ends at the previous token.
			/// The recognized token could end eariler,
			/// which is indiated at the last time when "finalState" becomes true.
			/// </p>
			/// <p>
			/// See the example for <see cref="RegexLexerWalker"/> about how to use this function.
			/// Code units are buffered until they form one Unicode scalar, and the DFA advances only when the scalar is complete.
			/// Before that, <paramref name="state"/> is unchanged, <paramref name="token"/> is -1, and both boolean outputs are false.
			/// One walker instance processes one sequential encoded input stream; do not interleave code units from different streams.
			/// The input must contain valid, complete UTF sequences.
			/// </p>
			/// </remarks>
			void										WalkDFA(T input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const;
			/// <summary>Step forward by one encoded code unit.</summary>
			/// <returns>Returns the new current state. It is used to walk the next character.</returns>
			/// <param name="input">One encoded code unit of <typeparamref name="T"/>.</param>
			/// <param name="state">The current state.</param>
			vint										WalkDFA(T input, vint state)const;
			/// <summary>Test whether an accepting state selects an extended token.</summary>
			bool										IsExtendedFinalState(vint state)const;
			/// <summary>Prepare the first-postfix search for an extended final state using the exact accepted opener in input code units.</summary>
			/// <remarks>An empty delimiter completes the token at the opener. Copies share the prefix table and advance independently.</remarks>
			ExtendedState								BeginExtended(vint state, const T* opener, vint length)const;
			/// <summary>Read one encoded unit after the opener. Returns true on the unit that completes the first postfix.</summary>
			/// <remarks>Pass the opener's extended final state and its search. Stop on success. An incomplete scalar leaves the search position unchanged.</remarks>
			bool										WalkExtended(T input, vint state, ExtendedState& searchingState)const;
			/// <summary>Read one complete Unicode scalar after the opener. Returns true on the scalar that completes the first postfix.</summary>
			bool										WalkScalarExtended(char32_t input, vint state, ExtendedState& searchingState)const;

			/// <summary>Test if the input text is a closed token.</summary>
			/// <returns>Returns true if the input text is a closed token.</returns>
			/// <param name="processExtendedToken">When true, a winning extended opener closes on the first complete postfix.</param>
			/// <param name="input">The input text.</param>
			/// <param name="length">Size of the input text in encoded code units of <typeparamref name="T"/>.</param>
			/// <remarks>
			/// <p>
			/// A closed token means that,
			/// there is a prefix that is a recognized token.
			/// At the same time, the input string itself could not be a token, or a prefix of any token.
			/// the recognized token has ended before reaching the end of the string.
			/// </p>
			/// <p>
			/// An unrecognized token is also considered as closed.
			/// </p>
			/// <p>
			/// For example, assume we have a token defined by "/d+./d+":
			/// <ul>
			///     <li>"2" is not a closed token, because it has not ended.</li>
			///     <li>
			///         "2.5." is a closed token, because it has ended at "2.5",
			///         and "2.5." could never be a prefix of any token,
			///         unless we have another token defined by "/d+./d+./d+".
			///     </li>
			/// </ul>
			/// </p>
			/// </remarks>
			/// <example><![CDATA[
			/// int main()
			/// {
			///     List<WString> tokenDefs;
			///     tokenDefs.Add(L"/d+./d+");
			///     tokenDefs.Add(L"/d+");
			///
			///     RegexLexer lexer(tokenDefs);
			///     RegexLexerWalker walker = lexer.Walk();
			///
			///     WString tests[] = { L".", L"2", L"2.", L"2.5", L"2.5." };
			///     for (auto test : From(tests))
			///     {
			///         if (walker.IsClosedToken(test.Buffer(), test.Length()))
			///         {
			///             Console::WriteLine(test + L" is a closed token.");
			///         }
			///         else
			///         {
			///             Console::WriteLine(test + L" is not a closed token.");
			///         }
			///     }
			/// }
			/// ]]></example>
			bool										IsClosedToken(const T* input, vint length, bool processExtendedToken = false)const;
			/// <summary>Test if the input is a closed token.</summary>
			/// <returns>Returns true if the input text is a closed token.</returns>
			/// <param name="processExtendedToken">When true, a winning extended opener closes on the first complete postfix.</param>
			/// <param name="input">The input text.</param>
			/// <remarks>
			/// <p>
			/// A closed token means that,
			/// there is a prefix that is a recognized token.
			/// At the same time, the input string itself could not be a token, or a prefix of any token.
			/// the recognized token has ended before reaching the end of the string.
			/// </p>
			/// <p>
			/// An unrecognized token is also considered as closed.
			/// </p>
			/// <p>
			/// For example, assume we have a token defined by "/d+./d+":
			/// <ul>
			///     <li>"2" is not a closed token, because it has not ended.</li>
			///     <li>
			///         "2.5." is a closed token, because it has ended at "2.5",
			///         and "2.5." could never be a prefix of any token,
			///         unless we have another token defined by "/d+./d+./d+".
			///     </li>
			/// </ul>
			/// </p>
			/// </remarks>
			/// <example><![CDATA[
			/// int main()
			/// {
			///     List<WString> tokenDefs;
			///     tokenDefs.Add(L"/d+./d+");
			///     tokenDefs.Add(L"/d+");
			///
			///     RegexLexer lexer(tokenDefs);
			///     RegexLexerWalker walker = lexer.Walk();
			///
			///     WString tests[] = { L".", L"2", L"2.", L"2.5", L"2.5." };
			///     for (auto test : From(tests))
			///     {
			///         if (walker.IsClosedToken(test))
			///         {
			///             Console::WriteLine(test + L" is a closed token.");
			///         }
			///         else
			///         {
			///             Console::WriteLine(test + L" is not a closed token.");
			///         }
			///     }
			/// }
			/// ]]></example>
			bool										IsClosedToken(const ObjectString<T>& input, bool processExtendedToken = false)const;
			/// <summary>Probe a zero-terminated buffer with an explicit boolean mode. Integer lengths select the bounded overload.</summary>
			template<typename TFlag> requires(std::is_same_v<TFlag, bool>)
			bool										IsClosedToken(const T* input, TFlag processExtendedToken)const;
		};

		using RegexLexerWalker = RegexLexerWalker_<wchar_t>;
	}

/***********************************************************************
Template Instantiation
***********************************************************************/

	namespace regex_internal
	{
		extern template struct DelimiterSearch<wchar_t>;
		extern template struct DelimiterSearch<char8_t>;
		extern template struct DelimiterSearch<char16_t>;
		extern template struct DelimiterSearch<char32_t>;
	}

	namespace regex
	{
		extern template bool RegexLexerWalker_<wchar_t>::IsClosedToken<bool>(const wchar_t*, bool)const;
		extern template bool RegexLexerWalker_<char8_t>::IsClosedToken<bool>(const char8_t*, bool)const;
		extern template bool RegexLexerWalker_<char16_t>::IsClosedToken<bool>(const char16_t*, bool)const;
		extern template bool RegexLexerWalker_<char32_t>::IsClosedToken<bool>(const char32_t*, bool)const;

		extern template class RegexLexerWalker_<wchar_t>;
		extern template class RegexLexerWalker_<char8_t>;
		extern template class RegexLexerWalker_<char16_t>;
		extern template class RegexLexerWalker_<char32_t>;
	}
}

#endif
