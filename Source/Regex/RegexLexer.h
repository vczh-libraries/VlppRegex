/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXLEXER
#define VCZH_REGEX_REGEXLEXER

#include "RegexTokens.h"
#include "RegexLexerWalker.h"
#include "RegexLexerColorizer.h"
#include "Replacer/RegexReplacer.h"

namespace vl
{
	namespace stream
	{
		class IStream;
	}

	namespace regex
	{

/***********************************************************************
RegexLexer Data Structures
***********************************************************************/

		/// <summary>A DFA opener and an optional replacer that formats its literal closing delimiter.</summary>
		template<typename T>
		struct RegexTokenDefinition_
		{
			/// <summary>The token opener. A definition with a trailing replacer may use captures.</summary>
			ObjectString<T>								tokenRegex;
			/// <summary>Empty for a pure token. Otherwise the formatted opener captures give the literal closing delimiter.</summary>
			ObjectString<T>								trailingReplacer;
		};

/***********************************************************************
RegexLexer
***********************************************************************/

		template<typename T>
		struct RegexLexerDefinition
		{
			struct ExtendedToken
			{
				RegexTokenDefinition_<T>				definition;
				Ptr<Regex_<T>>							regex;
				Ptr<regex_replacer::Expression<T>>		replacer;
			};

			regex_internal::PureInterpretor*			pure = nullptr;
			collections::Array<vint>					stateTokens;
			collections::List<Nullable<ExtendedToken>>	extensions;
			collections::Array<bool>					canReachExtension;

			~RegexLexerDefinition();
			bool										IsExtendedToken(vint id)const;
			bool										IsExtendedFinalState(vint state)const;
			ObjectString<T>								GetExtendedTokenPostfix(vint id, const ObjectString<T>& opener)const;
		};

		/// <summary>Lexical analyzer.</summary>
		/// <typeparam name="T">The character type of the regular expression itself.</typeparam>
		template<typename T>
		class RegexLexer_ : public Object
		{
			RegexLexerDefinition<T>						definition;

			RegexLexerDefinitionRef						BorrowDefinition()const;
			void										Initialize(const collections::IEnumerable<RegexTokenDefinition_<T>>& tokens);
			void										CompileExtension(vint id, const RegexTokenDefinition_<T>& tokenDefinition, Ptr<regex_internal::Expression> opener);
		public:
			NOT_COPYABLE(RegexLexer_<T>);

			/// <summary>Create a lexical analyzer by a set of regular expressions. [F:vl.regex.RegexToken.token] will be the index of the matched regular expression in the first argument.</summary>
			/// <param name="tokens">All regular expression, each one represent a kind of tokens.</param>
			RegexLexer_(const collections::IEnumerable<ObjectString<T>>& tokens);
			/// <summary>Create a lexer in definition order. An extended opener may contain captures. Its token ends at the first formatted delimiter following the opener.</summary>
			RegexLexer_(const collections::IEnumerable<RegexTokenDefinition_<T>>& tokens);
			/// <summary>Create a lexical analyzer from definitions storing in a stream. The definition should be serialized by <see cref="Serialize"/>.</summary>
			/// <param name="inputStream">The stream storing the definition.</param>
			RegexLexer_(stream::IStream& inputStream);
			~RegexLexer_() = default;

			/// <summary>Serialize the definition of the lexical analyzer.</summary>
			/// <param name="outputStream">The stream to store the definition.</param>
			void										Serialize(stream::IStream& outputStream);

			/// <summary>Tokenize an input text.</summary>
			/// <typeparam name="TInput">The encoded code-unit type of the text to parse.</typeparam>
			/// <returns>All tokens, including recognized tokens or unrecognized tokens. For unrecognized tokens, [F:vl.regex.RegexToken.token] will be -1.</returns>
			/// <param name="code">The text to tokenize.</param>
			/// <param name="proc">Configuration of all callbacks.</param>
			/// <param name="codeIndex">Extra information that will be copied to [F:vl.regex.RegexToken.codeIndex].</param>
			/// <remarks>Iteration invokes the supplied extend callback. An extended token includes its first closing delimiter. A missing delimiter makes the first scalar of the opener unrecognized. An empty formatted delimiter closes the token at the end of its opener.</remarks>
			template<typename TInput>
			RegexTokens_<TInput>							Parse(const ObjectString<TInput>& code, RegexProc_<TInput> proc = {}, vint codeIndex = -1)const;
			template<typename TInput>
			RegexTokens_<TInput>							Parse(const TInput* code, RegexProc_<TInput> proc = {}, vint codeIndex = -1)const;
			/// <summary>Create a walker that recognizes openers and their extended-token postfixes.</summary>
			/// <typeparam name="TInput">The character type of the text to parse.</typeparam>
			/// <returns>The walker.</returns>
			template<typename TInput>
			RegexLexerWalker_<TInput>					Walk()const;
			RegexLexerWalker_<wchar_t>					Walk()const;
			/// <summary>Create an incremental colorizer from this lexical analyzer.</summary>
			/// <typeparam name="TInput">The character type of the text to parse.</typeparam>
			/// <returns>The colorizer.</returns>
			/// <param name="proc">Configuration of all callbacks.</param>
			template<typename TInput>
			RegexLexerColorizer_<TInput>					Colorize(RegexProc_<TInput> proc)const;
		};

		using RegexTokenDefinition = RegexTokenDefinition_<wchar_t>;
		using RegexLexer = RegexLexer_<wchar_t>;

/***********************************************************************
Template Instantiation
***********************************************************************/

		extern template struct RegexLexerDefinition<wchar_t>;
		extern template struct RegexLexerDefinition<char8_t>;
		extern template struct RegexLexerDefinition<char16_t>;
		extern template struct RegexLexerDefinition<char32_t>;

		extern template RegexTokens_<wchar_t>			RegexLexer_<wchar_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		extern template RegexTokens_<wchar_t>			RegexLexer_<wchar_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		extern template RegexLexerWalker_<wchar_t>		RegexLexer_<wchar_t>::Walk<wchar_t>()const;
		extern template RegexLexerColorizer_<wchar_t>	RegexLexer_<wchar_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		extern template RegexTokens_<char8_t>			RegexLexer_<wchar_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		extern template RegexTokens_<char8_t>			RegexLexer_<wchar_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		extern template RegexLexerWalker_<char8_t>		RegexLexer_<wchar_t>::Walk<char8_t>()const;
		extern template RegexLexerColorizer_<char8_t>	RegexLexer_<wchar_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		extern template RegexTokens_<char16_t>			RegexLexer_<wchar_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		extern template RegexTokens_<char16_t>			RegexLexer_<wchar_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		extern template RegexLexerWalker_<char16_t>		RegexLexer_<wchar_t>::Walk<char16_t>()const;
		extern template RegexLexerColorizer_<char16_t>	RegexLexer_<wchar_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		extern template RegexTokens_<char32_t>			RegexLexer_<wchar_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		extern template RegexTokens_<char32_t>			RegexLexer_<wchar_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		extern template RegexLexerWalker_<char32_t>		RegexLexer_<wchar_t>::Walk<char32_t>()const;
		extern template RegexLexerColorizer_<char32_t>	RegexLexer_<wchar_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		extern template RegexTokens_<wchar_t>			RegexLexer_<char8_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		extern template RegexTokens_<wchar_t>			RegexLexer_<char8_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		extern template RegexLexerWalker_<wchar_t>		RegexLexer_<char8_t>::Walk<wchar_t>()const;
		extern template RegexLexerColorizer_<wchar_t>	RegexLexer_<char8_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		extern template RegexTokens_<char8_t>			RegexLexer_<char8_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		extern template RegexTokens_<char8_t>			RegexLexer_<char8_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		extern template RegexLexerWalker_<char8_t>		RegexLexer_<char8_t>::Walk<char8_t>()const;
		extern template RegexLexerColorizer_<char8_t>	RegexLexer_<char8_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		extern template RegexTokens_<char16_t>			RegexLexer_<char8_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		extern template RegexTokens_<char16_t>			RegexLexer_<char8_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		extern template RegexLexerWalker_<char16_t>		RegexLexer_<char8_t>::Walk<char16_t>()const;
		extern template RegexLexerColorizer_<char16_t>	RegexLexer_<char8_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		extern template RegexTokens_<char32_t>			RegexLexer_<char8_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		extern template RegexTokens_<char32_t>			RegexLexer_<char8_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		extern template RegexLexerWalker_<char32_t>		RegexLexer_<char8_t>::Walk<char32_t>()const;
		extern template RegexLexerColorizer_<char32_t>	RegexLexer_<char8_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		extern template RegexTokens_<wchar_t>			RegexLexer_<char16_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		extern template RegexTokens_<wchar_t>			RegexLexer_<char16_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		extern template RegexLexerWalker_<wchar_t>		RegexLexer_<char16_t>::Walk<wchar_t>()const;
		extern template RegexLexerColorizer_<wchar_t>	RegexLexer_<char16_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		extern template RegexTokens_<char8_t>			RegexLexer_<char16_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		extern template RegexTokens_<char8_t>			RegexLexer_<char16_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		extern template RegexLexerWalker_<char8_t>		RegexLexer_<char16_t>::Walk<char8_t>()const;
		extern template RegexLexerColorizer_<char8_t>	RegexLexer_<char16_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		extern template RegexTokens_<char16_t>			RegexLexer_<char16_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		extern template RegexTokens_<char16_t>			RegexLexer_<char16_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		extern template RegexLexerWalker_<char16_t>		RegexLexer_<char16_t>::Walk<char16_t>()const;
		extern template RegexLexerColorizer_<char16_t>	RegexLexer_<char16_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		extern template RegexTokens_<char32_t>			RegexLexer_<char16_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		extern template RegexTokens_<char32_t>			RegexLexer_<char16_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		extern template RegexLexerWalker_<char32_t>		RegexLexer_<char16_t>::Walk<char32_t>()const;
		extern template RegexLexerColorizer_<char32_t>	RegexLexer_<char16_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		extern template RegexTokens_<wchar_t>			RegexLexer_<char32_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		extern template RegexTokens_<wchar_t>			RegexLexer_<char32_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		extern template RegexLexerWalker_<wchar_t>		RegexLexer_<char32_t>::Walk<wchar_t>()const;
		extern template RegexLexerColorizer_<wchar_t>	RegexLexer_<char32_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		extern template RegexTokens_<char8_t>			RegexLexer_<char32_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		extern template RegexTokens_<char8_t>			RegexLexer_<char32_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		extern template RegexLexerWalker_<char8_t>		RegexLexer_<char32_t>::Walk<char8_t>()const;
		extern template RegexLexerColorizer_<char8_t>	RegexLexer_<char32_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		extern template RegexTokens_<char16_t>			RegexLexer_<char32_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		extern template RegexTokens_<char16_t>			RegexLexer_<char32_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		extern template RegexLexerWalker_<char16_t>		RegexLexer_<char32_t>::Walk<char16_t>()const;
		extern template RegexLexerColorizer_<char16_t>	RegexLexer_<char32_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		extern template RegexTokens_<char32_t>			RegexLexer_<char32_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		extern template RegexTokens_<char32_t>			RegexLexer_<char32_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		extern template RegexLexerWalker_<char32_t>		RegexLexer_<char32_t>::Walk<char32_t>()const;
		extern template RegexLexerColorizer_<char32_t>	RegexLexer_<char32_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		extern template class RegexLexer_<wchar_t>;
		extern template class RegexLexer_<char8_t>;
		extern template class RegexLexer_<char16_t>;
		extern template class RegexLexer_<char32_t>;
	}
}

#endif
