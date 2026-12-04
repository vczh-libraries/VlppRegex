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
		vint RegexLexerWalker_<T>::ReadScalar(const T* input, vint length, char32_t& scalar)
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::ReadScalar(const T*, vint, char32_t&)#"
			if constexpr (std::is_same_v<T, char32_t>)
			{
				scalar = *input;
				return 1;
			}
			else
			{
				vint size = encoding::UtfConversion<T>::To32(input, length, scalar);
				CHECK_ERROR(size > 0, ERROR_MESSAGE_PREFIX L"The input must contain valid, complete UTF sequences.");
				return size;
			}
#undef ERROR_MESSAGE_PREFIX
		}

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
		typename RegexLexerWalker_<T>::ExtendedState RegexLexerWalker_<T>::BeginExtended(vint state, const T* opener, vint length)const
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::BeginExtended(vint, const T*, vint)#"
			CHECK_ERROR(IsExtendedFinalState(state), ERROR_MESSAGE_PREFIX L"The opener must end in an extended final state.");
			vint id = definition.stateTokens[state];
			return ExtendedState(id, definition.GetExtendedTokenPostfix<char32_t>(id, opener, length));
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		bool RegexLexerWalker_<T>::WalkExtended(T input, vint state, ExtendedState& searchingState)const
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::WalkExtended(T, vint, ExtendedState&)#"
			CHECK_ERROR(IsExtendedFinalState(state), ERROR_MESSAGE_PREFIX L"The opener must end in an extended final state.");
			char32_t scalar;
			return ReadInput(input, scalar) != 0 && searchingState.Read(&scalar, 1) == 1;
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		bool RegexLexerWalker_<T>::WalkScalarExtended(char32_t input, vint state, ExtendedState& searchingState)const
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerWalker_<T>::WalkScalarExtended(char32_t, vint, ExtendedState&)#"
			CHECK_ERROR(IsExtendedFinalState(state), ERROR_MESSAGE_PREFIX L"The opener must end in an extended final state.");
			return searchingState.Read(&input, 1) == 1;
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		typename RegexLexerWalker_<T>::OpenerStatus RegexLexerWalker_<T>::ScanOpener(const T* input, vint length, vint previousLength, OpenerState& opener)const
		{
			if (previousLength == 0 && definition.pure->IsFinalState(opener.currentState))
			{
				opener.lastFinalState = opener.currentState;
			}
			vint end = 0;
			while (end < length)
			{
				char32_t scalar;
				end += ReadScalar(input + end, length - end, scalar);
				vint token;
				bool finalState, previousTokenStop;
				WalkScalarDFA(scalar, opener.currentState, token, finalState, previousTokenStop);
				// A restarted transition belongs to lookahead. Replay it from the winning opener.
				if (previousTokenStop) return OpenerStatus::Complete;
				if (finalState)
				{
					opener.lastFinalState = opener.currentState;
					opener.lastFinalLength = previousLength + end;
				}
			}
			if (definition.pure->IsDeadState(opener.currentState)) return OpenerStatus::Complete;
			if (opener.lastFinalState == opener.currentState && !definition.canReachExtension[opener.currentState]) return OpenerStatus::OrdinaryFragment;
			return OpenerStatus::Pending;
		}

		template<typename T>
		vint RegexLexerWalker_<T>::FindPostfix(const T* input, vint length, vint state, ExtendedState& searchingState)const
		{
			if (searchingState.delimiter.Length() == 0) return 0;
			vint end = 0;
			while (end < length)
			{
				char32_t scalar;
				end += ReadScalar(input + end, length - end, scalar);
				if (WalkScalarExtended(scalar, state, searchingState)) return end;
			}
			return -1;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const T* input, vint length, bool processExtendedToken)const
		{
			if (length == 0) return false;
			if (processExtendedToken && HasExtendedTokens())
			{
				OpenerState opener{ GetStartState() };
				if (ScanOpener(input, length, 0, opener) != OpenerStatus::Complete) return false;
				if (!IsExtendedFinalState(opener.lastFinalState)) return true;
				auto search = BeginExtended(opener.lastFinalState, input, opener.lastFinalLength);
				return FindPostfix(input + opener.lastFinalLength, length - opener.lastFinalLength, opener.lastFinalState, search) != -1;
			}
			vint state = definition.pure->GetStartState();
			encoding::UtfStringRangeToStringRangeReader<T, char32_t> reader(input, length);
			while (auto c = reader.Read())
			{
				state = definition.pure->Transit(c, state);
				if (state == -1) return true;
				if (definition.pure->IsDeadState(state)) return true;
			}
			return false;
		}

		template<typename T>
		bool RegexLexerWalker_<T>::IsClosedToken(const ObjectString<T>& input, bool processExtendedToken)const
		{
			return IsClosedToken(input.Buffer(), input.Length(), processExtendedToken);
		}

		template<typename T>
		template<typename TFlag> requires(std::is_same_v<TFlag, bool>)
		bool RegexLexerWalker_<T>::IsClosedToken(const T* input, TFlag processExtendedToken)const
		{
			return IsClosedToken(ObjectString<T>::Unmanaged(input), processExtendedToken);
		}

/***********************************************************************
Template Instantiation
***********************************************************************/

		template bool RegexLexerWalker_<wchar_t>::IsClosedToken<bool>(const wchar_t*, bool)const;
		template bool RegexLexerWalker_<char8_t>::IsClosedToken<bool>(const char8_t*, bool)const;
		template bool RegexLexerWalker_<char16_t>::IsClosedToken<bool>(const char16_t*, bool)const;
		template bool RegexLexerWalker_<char32_t>::IsClosedToken<bool>(const char32_t*, bool)const;

		template class RegexLexerWalker_<wchar_t>;
		template class RegexLexerWalker_<char8_t>;
		template class RegexLexerWalker_<char16_t>;
		template class RegexLexerWalker_<char32_t>;
	}
}
