/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXTOKENS
#define VCZH_REGEX_REGEXTOKENS

#include <Vlpp.h>

namespace vl
{
	namespace regex_internal
	{
		class PureInterpretor;
	}

	namespace regex
	{
		template<typename T>
		class RegexLexer_;

		template<typename T>
		struct RegexLexerDefinition;

		// The DFA tables are shared across input encodings. The typed definition supplies the compiled extensions.
		struct RegexLexerDefinitionRef
		{
			regex_internal::PureInterpretor*			pure;
			const collections::Array<vint>&				stateTokens;
			const collections::Array<bool>&				canReachExtension;

		private:
			Variant<
				const RegexLexerDefinition<wchar_t>*,
				const RegexLexerDefinition<char8_t>*,
				const RegexLexerDefinition<char16_t>*,
				const RegexLexerDefinition<char32_t>*
			>											definition;

		public:
			template<typename T>
			RegexLexerDefinitionRef(const RegexLexerDefinition<T>& source);

			bool										IsExtendedToken(vint id)const;
			bool										IsExtendedFinalState(vint state)const;
			template<typename TResult, typename TInput>
			ObjectString<TResult>						GetExtendedTokenPostfix(vint id, const TInput* opener, vint length)const;
		};

/***********************************************************************
Tokenizer
***********************************************************************/

		/// <summary>A token.</summary>
		/// <typeparam name="T">The encoded code-unit type.</typeparam>
		template<typename T>
		struct RegexToken_
		{
			/// <summary>Position in the input string in encoded code units of <typeparamref name="T"/>.</summary>
			vint										start;
			/// <summary>Size of this token in encoded code units of <typeparamref name="T"/>.</summary>
			vint										length;
			/// <summary>The token id, begins at 0, represents the regular expression in the list (the first argument in the contructor of <see cref="RegexLexer"/>) that matches this token. -1 means this token is produced by an error.</summary>
			vint										token;
			/// <summary>The pointer to where this token starts in the input string .</summary>
			/// <remarks>This pointer comes from an <see cref="ObjectString"/> that is being analyzed. Keep that string alive to keep this pointer valid.</remarks>
			const T*									reading;
			/// <summary>The "codeIndex" argument from [M:vl.regex.RegexLexer.Parse].</summary>
			vint										codeIndex;
			/// <summary>True if this token is complete. False if this token does not end here. This could happend when colorizing a text line by line.</summary>
			bool										completeToken;

			/// <summary>Row number of the first encoded code unit, begins at 0.</summary>
			vint										rowStart;
			/// <summary>Column number of the first encoded code unit, begins at 0.</summary>
			vint										columnStart;
			/// <summary>Row number of the last encoded code unit, begins at 0.</summary>
			vint										rowEnd;
			/// <summary>Column number of the last encoded code unit, begins at 0.</summary>
			vint										columnEnd;

			bool operator==(const RegexToken_<T>& _token)const
			{
				return length == _token.length && token == _token.token && reading == _token.reading;
			}
		};

		/// <summary>Token information for <see cref="RegexProc::extendProc"/>.</summary>
		struct RegexProcessingToken
		{
			/// <summary>
			/// The read only start position of the token in the same encoded code units as the callback buffer.
			/// This value will be -1 if <see cref="interTokenState"/> is not null.
			/// </summary>
			const vint									start;
			/// <summary>
			/// The length of the token in the same encoded code units as the callback buffer, allowing to be updated by the callback.
			/// When the callback returns, the length is not allowed to be decreased.
			/// This value will be -1 if <see cref="interTokenState"/> is not null.
			/// </summary>
			vint										length;
			/// <summary>
			/// The id of the token, allowing to be updated by the callback.
			/// </summary>
			vint										token;
			/// <summary>
			/// The flag indicating if this token is completed, allowing to be updated by the callback.
			/// </summary>
			bool										completeToken;
			/// <summary>
			/// The inter token state object, allowing to be updated by the callback.
			/// When the callback returns:
			/// <ul>
			///   <li>if the completeText parameter is true in <see cref="RegexProc::extendProc"/>, it should be nullptr.</li>
			///   <li>if the token does not end at the end of the input, it should not be nullptr.</li>
			///   <li>if a token is completed in one attemp of extending, it should be nullptr.</li>
			/// </ul>
			/// </summary>
			void*										interTokenState;

			RegexProcessingToken(vint _start, vint _length, vint _token, bool _completeToken, void* _interTokenState)
				:start(_start)
				, length(_length)
				, token(_token)
				, completeToken(_completeToken)
				, interTokenState(_interTokenState)
			{
			}
		};

		using RegexInterTokenStateDeleter = void(*)(void* interTokenState);
		template<typename T>
		using RegexTokenExtendProc = void(*)(void* argument, const T* reading, vint length, bool completeText, RegexProcessingToken& processingToken);
		using RegexTokenColorizeProc =  void(*)(void* argument, vint start, vint length, vint token);

		/// <summary>Callback procedures</summary>
		/// <typeparam name="T">The encoded code-unit type of callback buffers and lengths.</typeparam>
		template<typename T>
		struct RegexProc_
		{
			/// <summary>
			/// The deleter which deletes <see cref="RegexProcessingToken::interTokenState"/> created by <see cref="extendProc"/>.
			/// This callback is not called automatically.
			/// It is here to make the maintainance convenient for the caller.
			/// </summary>
			RegexInterTokenStateDeleter					deleter = nullptr;
			/// <summary>
			/// <p>The token extend callback. It is called after recognizing any token, and run a customized procedure to modify the token based on the given context.</p>
			/// <p>If the length parameter is -1, it means the caller does not measure the incoming text buffer, which automatically indicates that the buffer is null-terminated.</p>
			/// <p>If the length parameter is not -1, it means the number of available encoded code units of <typeparamref name="T"/> in the buffer.</p>
			/// <p>The completeText parameter could be true or false. When it is false, it means that the buffer does not contain all the text.</p>
			/// </summary>
			/// <remarks>
			/// <p>
			/// For a token with a trailing replacer, this callback receives the complete token through its delimiter.
			/// If coloring started it in an earlier buffer, reading starts at the saved opener and start is zero.
			/// The callback can extend into the remaining current input.
			/// </p>
			/// <p>
			/// This is very useful to recognize any token that cannot be expressed using a regular expression.
			/// For example, a C++ literal string R"tag(the conteng)tag".
			/// It is recommended to add a token for <b>R"tag(</b>,
			/// and then use this extend proc to search for a <b>)tag"</b> to complete the token.
			/// <b>IMPORTANT</b>: this feature could be implemented using extended tokens, here is just an example about how to write an equivalent extend proc.
			/// </p>
			/// <p>
			/// <b>Important</b>:
			/// when colorizing a text line by line,
			/// a cross-line token could be incomplete at the end of the line.
			/// Because a given buffer ends at the end of that line,
			/// the extend proc is not able to know right now about what is going on in the future.
			/// Here is what <see cref="RegexProcessingToken::interTokenState"/> is designed for,
			/// the extend proc can store anything it wants using that pointer.
			/// </p>
			/// <p>
			/// The caller can get this pointer from the return value of <see cref="RegexLexerColorizer::Colorize"/>.
			/// This pointer only available for cross-line tokens, it is obvious that one line produces at most one such pointer.
			/// Then the caller keeps calling that function to walk throught the whole string.
			/// When the return value is changed, the pointer is no longer used, and it can be deleted by calling <see cref="deleter"/> manually.
			/// </p>
			/// <p>
			/// The first argument is <see cref="argument"/>.
			/// </p>
			/// <p>
			/// The second argument is a pointer to the first encoded code unit of this token.
			/// If the previous token is incomplete, then the buffer begins at the first encoded code unit of the new buffer.
			/// </p>
			/// <p>
			/// The third argument is the length of the recognized token in encoded code units of <typeparamref name="T"/>.
			/// </p>
			/// <p>
			/// The fourth character indicates if the token is completed.
			/// Even if a token is completed, but the extend proc found that, the extend exceeds the end of the buffer,
			/// then it can update the value to make it incomplete.
			/// </p>
			/// <p>
			/// The fifth contains the context for this token. Fields except "start" are allowed to be updated by the extend proc.
			/// </p>
			/// </remarks>
			/// <example><![CDATA[
			/// int main()
			/// {
			///     List<WString> tokenDefs;
			///     tokenDefs.Add(L"/d+");
			///     tokenDefs.Add(L"[a-zA-Z_]/w*");
			///     tokenDefs.Add(L"\"([^\"/\\]|/\\/.)*\"");
			///     tokenDefs.Add(L"R\"[^(]*/(");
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
			///         L"    printf(\"This is a \\\"simple\\\" text.\");",
			///         L"    printf(R\"____(This is a",
			///         L"\"multiple lined\"",
			///         L"literal text)____\");",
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
			///     struct InterTokenState
			///     {
			///         WString postfix;
			///     };
			///
			///     RegexProc proc;
			///     proc.argument = &argument;
			///     proc.colorizeProc = [](void* argument, vint start, vint length, vint token)
			///     {
			///         // this is guaranteed by "proc.argument = &argument;"
			///         auto text = reinterpret_cast<Argument*>(argument)->processingText;
			///         Console::WriteLine(itow(token) + L": <" + WString(text + start, length) + L">");
			///     };
			///     proc.deleter = [](void* interTokenState)
			///     {
			///         delete reinterpret_cast<InterTokenState*>(interTokenState);
			///     };
			///     proc.extendProc = [](void* argument, const wchar_t* reading, vint length, bool completeText, RegexProcessingToken& processingToken)
			///     {
			///         // 3 is R"[^(]*/(
			///         // 7 is not used in tokenDefs, it is occupied to represent an extended literal string
			///         if (processingToken.token == 3 || processingToken.token == 7)
			///         {
			///             // for calling wcsstr, create a buffer that is zero terminated
			///             WString readingBuffer = length == -1 ? WString(reading, false) : WString(reading, length);
			///             reading = readingBuffer.Buffer();
			///
			///             // get the postfix, which is )____" in this case
			///             WString postfix;
			///             if (processingToken.interTokenState)
			///             {
			///                 postfix = reinterpret_cast<InterTokenState*>(processingToken.interTokenState)->postfix;
			///             }
			///             else
			///             {
			///                 postfix = L")" + WString(reading + 2, processingToken.length - 3) + L"\"";
			///             }
			///
			///             // try to find if the postfix, which is )____" in this case, appear in the given buffer
			///             auto find = wcsstr(reading, postfix.Buffer());
			///             if (find)
			///             {
			///                 // if we find the postfix, it means we find the end of the literal string
			///                 // here processingToken.token automatically becomes 7
			///                 // interTokenState needs to be nullptr to indicate this
			///                 processingToken.length = (vint)(find - reading) + postfix.Length();
			///                 processingToken.completeToken = true;
			///                 processingToken.interTokenState = nullptr;
			///             }
			///             else
			///             {
			///                 // if we don't find the postfix, it means the end of the literal string is in future lines
			///                 // we need to set the token to 7, which is the real token id for literal strings
			///                 // since we change any token from 3 to 7, 3 will never be passed to colorizeProc in "token" argument
			///                 processingToken.length = readingBuffer.Length();
			///                 processingToken.token = 7;
			///                 processingToken.completeToken = false;
			///
			///                 // we need to ensure that interTokenState is not nullptr, and we can save the postfix here
			///                 if (!completeText && !processingToken.interTokenState)
			///                 {
			///                     auto state = new InterTokenState;
			///                     state->postfix = postfix;
			///                     processingToken.interTokenState = state;
			///                 }
			///             }
			///         }
			///     };
			///
			///     RegexLexer lexer(tokenDefs);
			///     RegexLexerColorizer colorizer = lexer.Colorize(proc);
			///
			///     void* lastInterTokenState = nullptr;
			///     for (auto [line, index] : indexed(From(lines)))
			///     {
			///         Console::WriteLine(L"Begin line " + itow(index));
			///         argument.processingText = line;
			///         void* interTokenState = colorizer.Colorize(line, wcslen(line));
			///
			///         if (lastInterTokenState && lastInterTokenState != interTokenState)
			///         {
			///             // call the deleter manually
			///             proc.deleter(lastInterTokenState);
			///         }
			///         lastInterTokenState = interTokenState;
			///
			///         argument.processingText = nullptr;
			///         colorizer.Pass(L'\r');
			///         colorizer.Pass(L'\n');
			///         Console::WriteLine(L"");
			///     }
			/// }
			/// ]]></example>
			RegexTokenExtendProc<T>						extendProc = nullptr;
			/// <summary>
			/// <p>
			/// The colorizer callback. It is called when a token is recognized.
			/// </p>
			/// <p>
			/// The first argument is <see cref="argument"/>.
			/// </p>
			/// <p>
			/// The second argument is the position of the first encoded code unit of the token.
			/// </p>
			/// <p>
			/// The third argument is the length of the recognized token in encoded code units of <typeparamref name="T"/>.
			/// </p>
			/// <p>
			/// The fourth character is the regular expression in the list (the first argument in the contructor of <see cref="RegexLexer"/>) that matches this token.
			/// </p>
			/// </summary>
			RegexTokenColorizeProc						colorizeProc = nullptr;
			/// <summary>
			/// The argument object that is the first argument for <see cref="extendProc"/> and <see cref="colorizeProc"/>.
			/// </summary>
			void*										argument = nullptr;
		};

		/// <summary>A lexer cursor that can save its current position and processed lookahead.</summary>
		/// <typeparam name="T">The encoded code-unit type of the tokenized text.</typeparam>
		template<typename T>
		class IRegexTokenCursor_ : public virtual collections::IEnumerator<RegexToken_<T>>
		{
		public:
			/// <summary>Copy the current token and pending lookahead without running the token callback again.</summary>
			/// <returns>An independent cursor. The lexer and input buffer must outlive both cursors.</returns>
			virtual IRegexTokenCursor_<T>*				Copy() const = 0;
		};

		/// <summary>Token collection representing the result from the lexical analyzer. Call <see cref="RegexLexer::Parse"/> to create this object.</summary>
		/// <typeparam name="T">The encoded code-unit type of the tokenized text.</typeparam>
		/// <example><![CDATA[
		/// int main()
		/// {
		///     List<WString> tokenDefs;
		///     tokenDefs.Add(L"/d+");
		///     tokenDefs.Add(L"/w+");
		///     tokenDefs.Add(L"/s+");
		///
		///     RegexLexer lexer(tokenDefs);
		///     WString input = L"I have 2 books.";
		///     auto tokenResult = lexer.Parse(input);
		///
		///     for (auto token : tokenResult)
		///     {
		///         // input must be in a variable
		///         // because token.reading points to a position from input.Buffer();
		///         Console::WriteLine(itow(token.token) + L": <" + WString(token.reading, token.length) + L">");
		///     }
		/// }
		/// ]]></example>
		template<typename T>
		class RegexTokens_ : public collections::EnumerableBase<RegexToken_<T>>
		{
			template<typename U> friend class RegexLexer_;
		protected:
			RegexLexerDefinitionRef						definition;
			ObjectString<T>								code;
			vint										codeIndex;
			RegexProc_<T>								proc;

			RegexTokens_(const RegexLexerDefinitionRef& _definition, const ObjectString<T>& _code, vint _codeIndex, RegexProc_<T> _proc);
		public:
			RegexTokens_(const RegexTokens_<T>& tokens);
			~RegexTokens_() = default;

			collections::IEnumerator<RegexToken_<T>>*	CreateEnumerator() const override;

			/// <summary>Create a token reader that supports copying its current position.</summary>
			IRegexTokenCursor_<T>*						CreateCursor() const;

			/// <summary>Copy all tokens.</summary>
			/// <param name="tokens">Returns all tokens.</param>
			/// <param name="discard">A callback to decide which kind of tokens to discard. The input is [F:vl.regex.RegexToken.token]. Returns true to discard this kind of tokens.</param>
			/// <example><![CDATA[
			/// int main()
			/// {
			///     List<WString> tokenDefs;
			///     tokenDefs.Add(L"/d+");
			///     tokenDefs.Add(L"/w+");
			///     tokenDefs.Add(L"/s+");
			///
			///     RegexLexer lexer(tokenDefs);
			///     WString input = L"I have 2 books.";
			///     auto tokenResult = lexer.Parse(input);
			///
			///     List<RegexToken> filtered;
			///     tokenResult.ReadToEnd(filtered, [](vint token) { return token < 0 || token == 2; });
			///
			///     for (auto token : tokenResult)
			///     {
			///         // input must be in a variable
			///         // because token.reading points to a position from input.Buffer();
			///         Console::WriteLine(itow(token.token) + L": <" + WString(token.reading, token.length) + L">");
			///     }
			/// }
			/// ]]></example>
			void										ReadToEnd(collections::List<RegexToken_<T>>& tokens, bool(*discard)(vint)=0)const;
		};

		using RegexToken = RegexToken_<wchar_t>;
		using RegexProc = RegexProc_<wchar_t>;
		using IRegexTokenCursor = IRegexTokenCursor_<wchar_t>;
		using RegexTokens = RegexTokens_<wchar_t>;
	}

/***********************************************************************
Template Instantiation
***********************************************************************/

	namespace regex
	{
		extern template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<wchar_t>&);
		extern template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char8_t>&);
		extern template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char16_t>&);
		extern template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char32_t>&);

		extern template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, wchar_t>(vint, const wchar_t*, vint)const;
		extern template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char8_t>(vint, const char8_t*, vint)const;
		extern template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char16_t>(vint, const char16_t*, vint)const;
		extern template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char32_t>(vint, const char32_t*, vint)const;

		extern template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, wchar_t>(vint, const wchar_t*, vint)const;
		extern template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char8_t>(vint, const char8_t*, vint)const;
		extern template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char16_t>(vint, const char16_t*, vint)const;
		extern template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char32_t>(vint, const char32_t*, vint)const;

		extern template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, wchar_t>(vint, const wchar_t*, vint)const;
		extern template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char8_t>(vint, const char8_t*, vint)const;
		extern template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char16_t>(vint, const char16_t*, vint)const;
		extern template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char32_t>(vint, const char32_t*, vint)const;

		extern template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, wchar_t>(vint, const wchar_t*, vint)const;
		extern template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char8_t>(vint, const char8_t*, vint)const;
		extern template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char16_t>(vint, const char16_t*, vint)const;
		extern template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char32_t>(vint, const char32_t*, vint)const;

		extern template class RegexTokens_<wchar_t>;
		extern template class RegexTokens_<char8_t>;
		extern template class RegexTokens_<char16_t>;
		extern template class RegexTokens_<char32_t>;
	}
}

#endif
