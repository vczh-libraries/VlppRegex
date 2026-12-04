/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXLEXERCOLORIZER
#define VCZH_REGEX_REGEXLEXERCOLORIZER

#include "RegexTokens.h"
#include "RegexLexerWalker.h"

namespace vl
{
	namespace regex
	{

/***********************************************************************
RegexLexerColorizer
***********************************************************************/

		/// <summary>Lexical colorizer. Call <see cref="RegexLexer::Colorize"/> to create this object.</summary>
		/// <typeparam name="T">The encoded code-unit type of colorized buffers and callbacks.</typeparam>
		/// <example><![CDATA[
		/// int main()
		/// {
		///     List<WString> tokenDefs;
		///     tokenDefs.Add(L"/d+");
		///     tokenDefs.Add(L"[a-zA-Z_]/w*");
		///     tokenDefs.Add(L"[(){};]");
		///     tokenDefs.Add(L"/s+");
		///     tokenDefs.Add(L"///*+([^//*]|/*+[^//])*/*+//");
		///
		///     const wchar_t* lines[] = {
		///         L"/*********************",
		///         L"MAIN.CPP",
		///         L"*********************/",
		///         L"",
		///         L"int main()",
		///         L"{",
		///         L"    return 0;",
		///         L"}",
		///     };
		///
		///     struct Argument
		///     {
		///         // for a real colorizer, you can put a color buffer here.
		///         // the buffer is reused for every line of code.
		///         // but for the demo, I put the current processing text instead.
		///         // so that I am able to print what is processed.
		///         const wchar_t* processingText = nullptr;
		///     } argument;
		///
		///     RegexProc proc;
		///     proc.argument = &argument;
		///     proc.colorizeProc = [](void* argument, vint start, vint length, vint token)
		///     {
		///         // this is guaranteed by "proc.argument = &argument;"
		///         auto text = reinterpret_cast<Argument*>(argument)->processingText;
		///         Console::WriteLine(itow(token) + L": <" + WString(text + start, length) + L">");
		///     };
		///
		///     RegexLexer lexer(tokenDefs);
		///     RegexLexerColorizer colorizer = lexer.Colorize(proc);
		///
		///     for (auto [line, index] : indexed(From(lines)))
		///     {
		///         Console::WriteLine(L"Begin line " + itow(index));
		///         argument.processingText = line;
		///         colorizer.Colorize(line, wcslen(line));
		///
		///         argument.processingText = nullptr;
		///         colorizer.Pass(L'\r');
		///         colorizer.Pass(L'\n');
		///         Console::WriteLine(L"");
		///     }
		/// }
		/// ]]></example>
		template<typename T>
		class RegexLexerColorizer_ : public Object
		{
			template<typename U> friend class RegexLexer_;
			using Walker = RegexLexerWalker_<T>;
		public:
			struct TextBlock : Object
			{
				Ptr<const TextBlock>					older;
				Ptr<const TextBlock>					newer;
				ObjectString<T>							text;
				vint									height = 0;

				T*										CopyBefore(T* end)const;
			};

			struct TokenFragment : Object
			{
				Ptr<const TokenFragment>				previous;
				Ptr<const TextBlock>					block;
				vint									totalLength;
			};

			struct InternalState
			{
				vint									currentState = -1;
				vint									interTokenId = -1;
				void*									interTokenState = nullptr;
				T										readingBuffer[6] = {};
				vint									readingLength = 0;
				Ptr<const TokenFragment>				tokenText;
				vint									lastFinalState = -1;
				vint									lastFinalLength = 0;
				Nullable<typename Walker::ExtendedState>	delimiterSearch;
				vint									firstScalarLength = 0;
			};

		protected:
			Walker										walker;
			RegexProc_<T>								proc;
			InternalState								internalState;

			void										CallExtendProc(const T* reading, vint available, RegexProcessingToken& token);
			vint										WalkOneToken(const T* input, vint length, vint start, bool colorize);
			void										ColorizeExtendedTokens(const T* input, vint length, bool colorize);
			void										SaveFragment(const T* input, vint length);
			ObjectString<T>								JoinFragments(const T* input, vint length)const;

			RegexLexerColorizer_(const Walker& _walker, RegexProc_<T> _proc);
		public:
			RegexLexerColorizer_(const RegexLexerColorizer_<T>& colorizer) = default;
			~RegexLexerColorizer_() = default;

			/// <summary>Get the internal state.</summary>
			/// <returns>The internal state.</returns>
			/// <remarks>
			/// <p>
			/// If <see cref="Colorize"/> has not been called, the return value of this function is the start state.
			/// </p>
			/// <p>
			/// If a text is multi-lined, <see cref="Colorize"/> could be called line by line, and the internal state is changed.
			/// </p>
			/// <p>
			/// In order to colorize another piece of multi-lined text,
			/// you can either save the start state and call <see cref="SetInternalState"/> to reset the state,
			/// or call <see cref="RegexLexer::Colorize"/> for a new colorizer.
			/// </p>
			/// </remarks>
			InternalState								GetInternalState();
			/// <summary>Restore the colorizer to a specified state.</summary>
			/// <param name="state">The state to restore.</param>
			void										SetInternalState(InternalState state);
			/// <summary>Step forward by one encoded code unit without invoking the color callback.</summary>
			/// <param name="input">One encoded code unit of <typeparamref name="T"/>.</param>
			/// <remarks>Code units passed consecutively are buffered until one Unicode scalar is complete. Callbacks in <see cref="RegexProc"/> are invoked with the complete encoded source cluster <b>except colorizeProc</b>, which is from the second argument of the constructor of <see cref="RegexLexer"/>.</remarks>
			void										Pass(T input);
			/// <summary>Get the start DFA state number, which represents the correct state before colorizing any encoded code units.</summary>
			/// <returns>The DFA state number.</returns>
			vint										GetStartState()const;
			/// <summary>Colorize a text.</summary>
			/// <returns>An inter token state at the end of this line. It could be the same object to which is returned from the previous call.</returns>
			/// <param name="input">The text to colorize.</param>
			/// <param name="length">Size of the text in encoded code units of <typeparamref name="T"/>.</param>
			/// <remarks>
			/// <p>See <see cref="RegexProcessingToken::interTokenState"/> and <see cref="RegexProc::extendProc"/> for more information about the return value.</p>
			/// <p>Extended tokens receive provisional colors until their delimiter arrives. The extend callback then sees the complete token. Color spans always refer to this call's buffer.</p>
			/// <p>Callbacks in <see cref="RegexProc"/> will be called, which is from the second argument of the constructor of <see cref="RegexLexer"/>.</p>
			/// </remarks>
			void*										Colorize(const T* input, vint length);
		};

		using RegexLexerColorizer = RegexLexerColorizer_<wchar_t>;

/***********************************************************************
Template Instantiation
***********************************************************************/

		extern template class RegexLexerColorizer_<wchar_t>;
		extern template class RegexLexerColorizer_<char8_t>;
		extern template class RegexLexerColorizer_<char16_t>;
		extern template class RegexLexerColorizer_<char32_t>;
	}
}

#endif
