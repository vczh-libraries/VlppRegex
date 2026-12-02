/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXLEXER
#define VCZH_REGEX_REGEXLEXER

#include "RegexTokens.h"
#include "RegexLexerWalker.h"
#include "RegexLexerColorizer.h"

namespace vl
{
	namespace stream
	{
		class IStream;
	}

	namespace regex
	{

/***********************************************************************
RegexLexer
***********************************************************************/

		class RegexLexerBase_ abstract : public Object
		{
		protected:
			regex_internal::PureInterpretor*			pure = nullptr;
			collections::Array<vint>					stateTokens;

		public:
			~RegexLexerBase_();

			/// <summary>Tokenize an input text.</summary>
			/// <typeparam name="T">The encoded code-unit type of the text to parse.</typeparam>
			/// <returns>All tokens, including recognized tokens or unrecognized tokens. For unrecognized tokens, [F:vl.regex.RegexToken.token] will be -1.</returns>
			/// <param name="code">The text to tokenize.</param>
			/// <param name="proc">Configuration of all callbacks.</param>
			/// <param name="codeIndex">Extra information that will be copied to [F:vl.regex.RegexToken.codeIndex].</param>
			/// <remarks>Callbacks in <see cref="RegexProc"/> will be called when iterating through tokens, which is from the second argument of the constructor of <see cref="RegexLexer"/>.</remarks>
			template<typename T>
			RegexTokens_<T>								Parse(const ObjectString<T>& code, RegexProc_<T> proc = {}, vint codeIndex = -1)const;
			template<typename T>
			RegexTokens_<T>								Parse(const T* code, RegexProc_<T> proc = {}, vint codeIndex = -1) const { return Parse<T>(ObjectString<T>(code), proc, codeIndex); }
			/// <summary>Create a equivalence walker from this lexical analyzer. A walker enable you to walk throught characters one by one,</summary>
			/// <typeparam name="TInput>The character type of the text to parse.</typeparam>
			/// <returns>The walker.</returns>
			template<typename T>
			RegexLexerWalker_<T>						Walk()const;
			RegexLexerWalker_<wchar_t>					Walk()const;
			/// <summary>Create a equivalence colorizer from this lexical analyzer.</summary>
			/// <typeparam name="TInput>The character type of the text to parse.</typeparam>
			/// <returns>The colorizer.</returns>
			/// <param name="proc">Configuration of all callbacks.</param>
			template<typename T>
			RegexLexerColorizer_<T>						Colorize(RegexProc_<T> proc)const;
		};

		/// <summary>Lexical analyzer.</summary>
		/// <typeparam name="T>The character type of the regular expression itself.</typeparam>
		template<typename T>
		class RegexLexer_ : public RegexLexerBase_
		{
		public:
			NOT_COPYABLE(RegexLexer_<T>);

			/// <summary>Create a lexical analyzer by a set of regular expressions. [F:vl.regex.RegexToken.token] will be the index of the matched regular expression in the first argument.</summary>
			/// <param name="tokens">All regular expression, each one represent a kind of tokens.</param>
			RegexLexer_(const collections::IEnumerable<ObjectString<T>>& tokens);
			/// <summary>Create a lexical analyzer from definitions storing in a stream. The definition should be serialized by <see cref="Serialize"/>.</summary>
			/// <param name="inputStream">The stream storing the definition.</param>
			RegexLexer_(stream::IStream& inputStream);
			~RegexLexer_() = default;

			/// <summary>Serialize the definition of the lexical analyzer.</summary>
			/// <param name="outputStream">The stream to store the definition.</param>
			void				Serialize(stream::IStream & outputStream);
		};

/***********************************************************************
Template Instantiation
***********************************************************************/

		extern template RegexTokens_<wchar_t>				RegexLexerBase_::Parse<wchar_t>			(const ObjectString<wchar_t>& code, RegexProc_<wchar_t> _proc, vint codeIndex)const;
		extern template RegexLexerWalker_<wchar_t>			RegexLexerBase_::Walk<wchar_t>			()const;
		extern template RegexLexerColorizer_<wchar_t>		RegexLexerBase_::Colorize<wchar_t>		(RegexProc_<wchar_t> _proc)const;

		extern template RegexTokens_<char8_t>				RegexLexerBase_::Parse<char8_t>			(const ObjectString<char8_t>& code, RegexProc_<char8_t> _proc, vint codeIndex)const;
		extern template RegexLexerWalker_<char8_t>			RegexLexerBase_::Walk<char8_t>			()const;
		extern template RegexLexerColorizer_<char8_t>		RegexLexerBase_::Colorize<char8_t>		(RegexProc_<char8_t> _proc)const;

		extern template RegexTokens_<char16_t>				RegexLexerBase_::Parse<char16_t>		(const ObjectString<char16_t>& code, RegexProc_<char16_t> _proc, vint codeIndex)const;
		extern template RegexLexerWalker_<char16_t>			RegexLexerBase_::Walk<char16_t>			()const;
		extern template RegexLexerColorizer_<char16_t>		RegexLexerBase_::Colorize<char16_t>		(RegexProc_<char16_t> _proc)const;

		extern template RegexTokens_<char32_t>				RegexLexerBase_::Parse<char32_t>		(const ObjectString<char32_t>& code, RegexProc_<char32_t> _proc, vint codeIndex)const;
		extern template RegexLexerWalker_<char32_t>			RegexLexerBase_::Walk<char32_t>			()const;
		extern template RegexLexerColorizer_<char32_t>		RegexLexerBase_::Colorize<char32_t>		(RegexProc_<char32_t> _proc)const;

		extern template class RegexLexer_<wchar_t>;
		extern template class RegexLexer_<char8_t>;
		extern template class RegexLexer_<char16_t>;
		extern template class RegexLexer_<char32_t>;

		using RegexLexer = RegexLexer_<wchar_t>;
	}
}

#endif
