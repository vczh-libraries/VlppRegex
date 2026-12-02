/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexLexerWalker.h"
#include "RegexPure.h"

namespace vl
{
	namespace regex
	{
		using namespace collections;
		using namespace regex_internal;

/***********************************************************************
RegexLexerWalker_<T>
***********************************************************************/

		template<typename T>
		RegexLexerWalker_<T>::RegexLexerWalker_(PureInterpretor* _pure, const Array<vint>& _stateTokens)
			:pure(_pure)
			, stateTokens(_stateTokens)
		{
		}

		template<typename T>
		RegexLexerWalker_<T>::RegexLexerWalker_(const RegexLexerWalker_<T>& tokens)
			: pure(tokens.pure)
			, stateTokens(tokens.stateTokens)
			, readingLength(tokens.readingLength)
		{
			for (vint i = 0; i < readingLength; i++)
			{
				readingBuffer[i] = tokens.readingBuffer[i];
			}
		}

		template<typename T>
		vint RegexLexerWalker_<T>::GetStartState()const
		{
			return pure->GetStartState();
		}

		template<typename T>
		vint RegexLexerWalker_<T>::GetRelatedToken(vint state)const
		{
			vint finalState = state == -1 ? -1 : pure->GetRelatedFinalState(state);
			return finalState == -1 ? -1 : stateTokens.Get(finalState);
		}

		template<typename T>
		vint RegexLexerWalker_<T>::ReadInput(T input, char32_t& scalar)const
		{
			if constexpr (std::is_same_v<T, char32_t>)
			{
				scalar = input;
				return 1;
			}
			else
			{
				static_assert(encoding::UtfConversion<T>::BufferLength <= 6);
				CHECK_ERROR(
					readingLength < encoding::UtfConversion<T>::BufferLength,
					L"RegexLexerWalker::Walk(T)#The input must contain valid, complete UTF sequences."
				);
				readingBuffer[readingLength++] = input;
				vint length = encoding::UtfConversion<T>::To32(readingBuffer, readingLength, scalar);
				if (length == -1)
				{
					CHECK_ERROR(
						readingLength < encoding::UtfConversion<T>::BufferLength,
						L"RegexLexerWalker::Walk(T)#The input must contain valid, complete UTF sequences."
					);
					return 0;
				}
				CHECK_ERROR(
					length == readingLength,
					L"RegexLexerWalker::Walk(T)#The input must contain valid, complete UTF sequences."
				);
				readingLength = 0;
				return length;
			}
		}

		template<typename T>
		void RegexLexerWalker_<T>::WalkScalar(char32_t input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const
		{
			vint previousState = state;
			token = -1;
			finalState = false;
			previousTokenStop = false;
			if (state == -1)
			{
				state = pure->GetStartState();
				previousTokenStop = true;
			}

			state = pure->Transit(input, state);
			if (state == -1)
			{
				previousTokenStop = true;
				if (previousState == -1)
				{
					finalState = true;
					return;
				}
				else if (pure->IsFinalState(previousState))
				{
					state = pure->Transit(input, pure->GetStartState());
				}
			}
			if (pure->IsFinalState(state))
			{
				token = stateTokens.Get(state);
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
		void RegexLexerWalker_<T>::Walk(T input, vint& state, vint& token, bool& finalState, bool& previousTokenStop)const
		{
			token = -1;
			finalState = false;
			previousTokenStop = false;
			char32_t scalar = 0;
			if (ReadInput(input, scalar) == 0) return;
			WalkScalar(scalar, state, token, finalState, previousTokenStop);
		}

		template<typename T>
		vint RegexLexerWalker_<T>::Walk(T input, vint state)const
		{
			vint token = -1;
			bool finalState = false;
			bool previousTokenStop = false;
			Walk(input, state, token, finalState, previousTokenStop);
			return state;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const T* input, vint length)const
		{
			vint state = pure->GetStartState();
			encoding::UtfStringRangeToStringRangeReader<T, char32_t> reader(input, length);
			while (auto c = reader.Read())
			{
				state = pure->Transit(c, state);
				if (state == -1) return true;
				if (pure->IsDeadState(state)) return true;
			}
			return false;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const ObjectString<T>& input)const
		{
			return IsClosedToken(input.Buffer(), input.Length());
		}

/***********************************************************************
Template Instantiation
***********************************************************************/

		template class RegexLexerWalker_<wchar_t>;
		template class RegexLexerWalker_<char8_t>;
		template class RegexLexerWalker_<char16_t>;
		template class RegexLexerWalker_<char32_t>;
	}
}
