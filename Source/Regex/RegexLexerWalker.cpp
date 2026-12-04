/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexLexerWalker.h"
#include "RegexPure.h"

namespace vl
{
	namespace regex_internal
	{
/***********************************************************************
DelimiterSearch
***********************************************************************/

		static vint AdvanceDelimiterPrefix(const char32_t* text, const collections::Array<vint>& prefixes, vint matched, char32_t scalar)
		{
			while (matched > 0 && text[matched] != scalar) matched = prefixes[matched - 1];
			return text[matched] == scalar ? matched + 1 : matched;
		}

		template<typename TInput>
		DelimiterSearch::DelimiterSearch(const regex::RegexLexerWalker_<TInput>& walker, vint finalState, const TInput* opener, vint length)
			: tokenId(walker.definition.stateTokens[finalState])
			, delimiter(walker.definition.template GetExtendedTokenPostfix<char32_t>(tokenId, opener, length))
		{
			if (delimiter.Length() > 0)
			{
				auto prefixes = Ptr(new collections::Array<vint>(delimiter.Length()));
				auto& table = *prefixes.Obj();
				table[0] = 0;
				for (vint i = 1; i < delimiter.Length(); i++)
				{
					table[i] = AdvanceDelimiterPrefix(delimiter.Buffer(), table, table[i - 1], delimiter[i]);
				}
				prefixLengths = prefixes;
			}
		}

		bool DelimiterSearch::Read(char32_t scalar)
		{
			if (matchedPrefixLength == delimiter.Length()) return false;
			matchedPrefixLength = AdvanceDelimiterPrefix(delimiter.Buffer(), *prefixLengths.Obj(), matchedPrefixLength, scalar);
			return matchedPrefixLength == delimiter.Length();
		}
	}

	namespace regex
	{
/***********************************************************************
RegexLexerWalker_<T> (ReadInput)
***********************************************************************/

		template<typename T>
		vint RegexLexerWalker_<T>::ReadInput(T input, char32_t& scalar)const
		{
			return ReadInput(input, scalar, readingBuffer, readingLength);
		}

		template<typename T>
		vint RegexLexerWalker_<T>::ReadInput(T input, char32_t& scalar, T(&readingBuffer)[6], vint& readingLength)
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::ReadInput(T, char32_t&, T(&)[6], vint&)#"
			if constexpr (std::is_same_v<T, char32_t>)
			{
				scalar = input;
				return 1;
			}
			else
			{
				static_assert(encoding::UtfConversion<T>::BufferLength <= 6);
				if (readingLength == 0 && static_cast<char32_t>(input) < 0x80)
				{
					scalar = input;
					return 1;
				}
				CHECK_ERROR(
					readingLength < encoding::UtfConversion<T>::BufferLength,
					ERROR_MESSAGE_PREFIX L"The input must contain valid, complete UTF sequences."
				);
				readingBuffer[readingLength++] = input;
				vint length = encoding::UtfConversion<T>::To32(readingBuffer, readingLength, scalar);
				if (length == -1)
				{
					CHECK_ERROR(
						readingLength < encoding::UtfConversion<T>::BufferLength,
						ERROR_MESSAGE_PREFIX L"The input must contain valid, complete UTF sequences."
					);
					return 0;
				}
				CHECK_ERROR(
					length == readingLength,
					ERROR_MESSAGE_PREFIX L"The input must contain valid, complete UTF sequences."
				);
				readingLength = 0;
				return length;
			}
#undef ERROR_MESSAGE_PREFIX
		}

/***********************************************************************
RegexLexerWalker_<T> (WalkDFA)
***********************************************************************/

		template<typename T>
		void RegexLexerWalker_<T>::WalkScalarDFA(char32_t input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const
		{
			vint previousState = state;
			token = -1;
			finalState = false;
			previousTokenStop = false;
			if (state == -1)
			{
				state = definition.pure->GetStartState();
				previousTokenStop = true;
			}

			state = definition.pure->Transit(input, state);
			if (state == -1)
			{
				previousTokenStop = true;
				if (previousState == -1)
				{
					finalState = true;
					return;
				}
				else if (definition.pure->IsFinalState(previousState))
				{
					state = definition.pure->Transit(input, definition.pure->GetStartState());
				}
			}
			if (definition.pure->IsFinalState(state))
			{
				token = definition.stateTokens.Get(state);
				finalState = true;
				return;
			}
			else
			{
				finalState = state == -1;
				return;
			}
		}

		template<typename T>
		void RegexLexerWalker_<T>::WalkDFA(T input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const
		{
			token = -1;
			finalState = false;
			previousTokenStop = false;
			char32_t scalar = 0;
			if (ReadInput(input, scalar) == 0) return;
			WalkScalarDFA(scalar, state, token, finalState, previousTokenStop);
		}

		template<typename T>
		vint RegexLexerWalker_<T>::WalkDFA(T input, vint state)const
		{
			vint token = -1;
			bool finalState = false;
			bool previousTokenStop = false;
			WalkDFA(input, state, token, finalState, previousTokenStop);
			return state;
		}

/***********************************************************************
RegexLexerWalker_<T> (public)
***********************************************************************/

		template<typename T>
		RegexLexerWalker_<T>::RegexLexerWalker_(const RegexLexerDefinitionRef& _definition)
			: definition(_definition)
		{
		}

		template<typename T>
		RegexLexerWalker_<T>::RegexLexerWalker_(const RegexLexerWalker_<T>& walker) = default;

		template<typename T>
		vint RegexLexerWalker_<T>::GetStartState()const
		{
			return definition.pure->GetStartState();
		}

		template<typename T>
		vint RegexLexerWalker_<T>::GetRelatedToken(vint state)const
		{
			vint finalState = state == -1 ? -1 : definition.pure->GetRelatedFinalState(state);
			return finalState == -1 ? -1 : definition.stateTokens.Get(finalState);
		}

		template<typename T>
		bool RegexLexerWalker_<T>::HasExtendedTokens()const
		{
			return definition.canReachExtension.Count() != 0;
		}

		template<typename T>
		vint RegexLexerWalker_<T>::GetFinalToken(vint state)const
		{
			return definition.pure->IsFinalState(state) ? definition.stateTokens[state] : -1;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsExtendedFinalState(vint state)const
		{
			return definition.IsExtendedFinalState(state);
		}

		template<typename T>
		bool RegexLexerWalker_<T>::WalkExtended(T input, vint state, ExtendedState& searchingState)const
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::WalkExtended(T, vint, ExtendedState&)#"
			CHECK_ERROR(IsExtendedFinalState(state), ERROR_MESSAGE_PREFIX L"The opener must end in an extended final state.");
			char32_t scalar;
			return ReadInput(input, scalar) != 0 && searchingState.Read(scalar);
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const T* input, vint length, bool processExtendedToken)const
		{
			if (length <= 0) return false;
			struct SavedInput
			{
				const RegexLexerWalker_& walker;
				decltype(readingBuffer) buffer;
				vint length;

				~SavedInput()
				{
					memcpy(walker.readingBuffer, buffer, sizeof(buffer));
					walker.readingLength = length;
				}
			} saved{ *this, {}, readingLength };
			memcpy(saved.buffer, readingBuffer, sizeof(readingBuffer));
			memset(readingBuffer, 0, sizeof(readingBuffer));
			readingLength = 0;

			vint state = GetStartState();
			vint lastFinalState = GetFinalToken(state) == -1 ? -1 : state;
			vint openerLength = 0;
			vint i = 0;
			for (; i < length; i++)
			{
				vint token;
				bool finalState, previousTokenStop;
				WalkDFA(input[i], state, token, finalState, previousTokenStop);
				if (previousTokenStop) break;
				if (finalState)
				{
					lastFinalState = state;
					openerLength = i + 1;
				}
				if (readingLength == 0 && definition.pure->IsDeadState(state)) break;
			}
			if (i == length) return false;
			if (!processExtendedToken || !IsExtendedFinalState(lastFinalState)) return true;
			ExtendedState search(*this, lastFinalState, input, openerLength);
			if (search.delimiter.Length() == 0) return true;
			for (i = openerLength; i < length; i++)
			{
				if (WalkExtended(input[i], lastFinalState, search)) return true;
			}
			return false;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const ObjectString<T>& input, bool processExtendedToken)const
		{
			return IsClosedToken(input.Buffer(), input.Length(), processExtendedToken);
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const T* input, bool processExtendedToken)const
		{
			return IsClosedToken(ObjectString<T>::Unmanaged(input), processExtendedToken);
		}
	}

/***********************************************************************
Template Instantiation
***********************************************************************/

	namespace regex_internal
	{
		template DelimiterSearch::DelimiterSearch(const regex::RegexLexerWalker_<wchar_t>&, vint, const wchar_t*, vint);
		template DelimiterSearch::DelimiterSearch(const regex::RegexLexerWalker_<char8_t>&, vint, const char8_t*, vint);
		template DelimiterSearch::DelimiterSearch(const regex::RegexLexerWalker_<char16_t>&, vint, const char16_t*, vint);
		template DelimiterSearch::DelimiterSearch(const regex::RegexLexerWalker_<char32_t>&, vint, const char32_t*, vint);
	}

	namespace regex
	{
		template class RegexLexerWalker_<wchar_t>;
		template class RegexLexerWalker_<char8_t>;
		template class RegexLexerWalker_<char16_t>;
		template class RegexLexerWalker_<char32_t>;
	}
}
