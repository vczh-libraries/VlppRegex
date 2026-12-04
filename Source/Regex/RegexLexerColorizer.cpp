/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexLexerColorizer.h"
#include "RegexPure.h"

namespace vl
{
	namespace regex
	{

/***********************************************************************
RegexLexerColorizer_<T>
***********************************************************************/

		template<typename T>
		RegexLexerColorizer_<T>::RegexLexerColorizer_(const Walker& _walker, RegexProc_<T> _proc)
			:walker(_walker)
			, proc(_proc)
		{
			internalState.currentState = walker.GetStartState();
		}

		template<typename T>
		typename RegexLexerColorizer_<T>::InternalState RegexLexerColorizer_<T>::GetInternalState()
		{
			return internalState;
		}

		template<typename T>
		void RegexLexerColorizer_<T>::SetInternalState(InternalState state)
		{
			internalState = state;
		}

		template<typename T>
		void RegexLexerColorizer_<T>::Pass(T input)
		{
			char32_t scalar;
			vint length = Walker::ReadInput(input, scalar, internalState.readingBuffer, internalState.readingLength);
			if (length == 0) return;
			const T* buffer = length == 1 ? &input : internalState.readingBuffer;
			if (walker.HasExtendedTokens())
				ColorizeExtendedTokens(buffer, length, false);
			else
				WalkOneToken(buffer, length, 0, false);
		}

		template<typename T>
		vint RegexLexerColorizer_<T>::GetStartState()const
		{
			return walker.GetStartState();
		}

		template<typename T>
		void RegexLexerColorizer_<T>::CallExtendProc(const T* reading, vint available, RegexProcessingToken& token)
		{
			vint oldTokenLength = token.length;
			proc.extendProc(proc.argument, reading, available, false, token);
#if _DEBUG
			{
				bool pausedAtTheEnd = token.length == available && !token.completeToken;
				CHECK_ERROR(
					token.completeToken || pausedAtTheEnd,
					L"RegexLexerColorizer::WalkOneToken(const T*, vint, vint, bool)#The extendProc is not allowed pause before the end of the input."
				);
				CHECK_ERROR(
					token.completeToken || token.token != -1,
					L"RegexLexerColorizer::WalkOneToken(const T*, vint, vint, bool)#The extendProc is not allowed to pause without a valid token id."
				);
				CHECK_ERROR(
					oldTokenLength <= token.length && token.length <= available,
					L"RegexLexerColorizer::CallExtendProc#The callback length must include the token and fit the available input."
				);
				CHECK_ERROR(
					(token.interTokenState == nullptr) == !pausedAtTheEnd,
					L"RegexLexerColorizer::Colorize(const T*, vint)#The extendProc should return an inter token state object if and only if a valid token does not end at the end of the input."
				);
			}
#endif
			if ((internalState.interTokenState = token.interTokenState))
			{
				internalState.interTokenId = token.token;
			}
		}

		template<typename T>
		vint RegexLexerColorizer_<T>::WalkOneToken(const T* input, vint length, vint start, bool colorize)
		{
			if (internalState.interTokenState)
			{
				RegexProcessingToken token(-1, -1, internalState.interTokenId, false, internalState.interTokenState);
				proc.extendProc(proc.argument, input, length, false, token);
#if _DEBUG
				{
					bool pausedAtTheEnd = token.length == length && !token.completeToken;
					CHECK_ERROR(
						token.completeToken || pausedAtTheEnd,
						L"RegexLexerColorizer::WalkOneToken(const T*, vint, vint, bool)#The extendProc is not allowed to pause before the end of the input."
					);
					CHECK_ERROR(
						token.completeToken || token.token == internalState.interTokenId,
						L"RegexLexerColorizer::WalkOneToken(const T*, vint, vint, bool)#The extendProc is not allowed to continue pausing with a different token id."
					);
					CHECK_ERROR(
						(token.interTokenState == nullptr) == !pausedAtTheEnd,
						L"RegexLexerColorizer::Colorize(const T*, vint)#The extendProc should return an inter token state object if and only if a valid token does not end at the end of the input."
					);
				}
#endif
				if (colorize)
				{
					proc.colorizeProc(proc.argument, 0, token.length, token.token);
				}
				if (!(internalState.interTokenState = token.interTokenState))
				{
					internalState.interTokenId = -1;
				}
				return token.length;
			}

			vint lastFinalStateLength = 0;
			vint lastFinalStateToken = -1;
			vint lastFinalStateState = -1;

			vint tokenStartState = internalState.currentState;
			auto pure = walker.definition.pure;
			encoding::UtfStringRangeToStringRangeReader<T, char32_t> reader(input + start, length - start);
			while (auto c = reader.Read())
			{
				auto cluster = reader.SourceCluster();
				vint i = start + cluster.index;
				vint next = i + cluster.size;
				vint previousState = internalState.currentState;
				internalState.currentState = pure->Transit(c, previousState);
				if (internalState.currentState == -1)
				{
					// The first scalar after a saved fragment can also begin a new token.
					if (previousState == -1 || pure->IsFinalState(previousState))
						internalState.currentState = pure->Transit(c, GetStartState());
					if (proc.extendProc && lastFinalStateToken != -1)
					{
						RegexProcessingToken token(start, lastFinalStateLength, lastFinalStateToken, true, nullptr);
						CallExtendProc(input + start, length - start, token);
						if (colorize) proc.colorizeProc(proc.argument, start, token.length, token.token);
						if (token.completeToken)
						{
							internalState.currentState = walker.GetStartState();
						}
						return start + token.length;
					}
					else if (i == start)
					{
						if (tokenStartState == GetStartState())
						{
							if (colorize)
							{
								proc.colorizeProc(proc.argument, start, cluster.size, -1);
							}
							internalState.currentState = walker.GetStartState();
							return next;
						}
					}
					else
					{
						if (colorize)
						{
							proc.colorizeProc(proc.argument, start, lastFinalStateLength, lastFinalStateToken);
						}
						internalState.currentState = lastFinalStateState;
						return start + lastFinalStateLength;
					}
				}

				if (internalState.currentState == -1 || pure->IsFinalState(internalState.currentState))
				{
					lastFinalStateLength = next - start;
					lastFinalStateState = internalState.currentState;
					lastFinalStateToken = lastFinalStateState == -1 ? -1 : walker.definition.stateTokens[lastFinalStateState];
				}
			}

			if (lastFinalStateToken != -1 && start + lastFinalStateLength == length)
			{
				if (proc.extendProc)
				{
					RegexProcessingToken token(start, lastFinalStateLength, lastFinalStateToken, true, nullptr);
					CallExtendProc(input + start, length - start, token);
					if (colorize) proc.colorizeProc(proc.argument, start, token.length, token.token);
				}
				else if (colorize)
				{
					proc.colorizeProc(proc.argument, start, lastFinalStateLength, lastFinalStateToken);
				}
			}
			else if (colorize)
			{
				proc.colorizeProc(proc.argument, start, length - start, walker.GetRelatedToken(internalState.currentState));
			}
			return length;
		}

/***********************************************************************
Incremental recognition of extended tokens
***********************************************************************/

		template<typename T>
		T* RegexLexerColorizer_<T>::TextBlock::CopyBefore(T* end)const
		{
			end -= text.Length();
			memcpy(end, text.Buffer(), text.Length() * sizeof(T));
			if (newer)
			{
				end = newer->CopyBefore(end);
				end = older->CopyBefore(end);
			}
			return end;
		}

		template<typename T>
		void RegexLexerColorizer_<T>::SaveFragment(const T* input, vint length)
		{
			auto block = Ptr(new TextBlock);
			block->text = ObjectString<T>::CopyFrom(input, length);
			auto fragment = Ptr(new TokenFragment);
			auto previous = internalState.tokenText;
			fragment->totalLength = length + (previous ? previous->totalLength : 0);
			// Joining the two newest equal-height blocks keeps append constant-time and destruction logarithmic in depth.
			if (previous && previous->previous && previous->block->height == previous->previous->block->height)
			{
				block->newer = previous->block;
				block->older = previous->previous->block;
				block->height = block->newer->height + 1;
				fragment->previous = previous->previous->previous;
			}
			else
			{
				fragment->previous = previous;
			}
			fragment->block = block;
			internalState.tokenText = fragment;
		}

		template<typename T>
		ObjectString<T> RegexLexerColorizer_<T>::JoinFragments(const T* input, vint length)const
		{
			auto fragment = internalState.tokenText.Obj();
			auto total = fragment->totalLength + length;
			auto buffer = new T[total + 1];
			auto end = buffer + fragment->totalLength;
			memcpy(end, input, length * sizeof(T));
			while (fragment)
			{
				end = fragment->block->CopyBefore(end);
				fragment = fragment->previous.Obj();
			}
			buffer[total] = 0;
			return ObjectString<T>::TakeOver(buffer, total);
		}

		template<typename T>
		void RegexLexerColorizer_<T>::ColorizeExtendedTokens(const T* input, vint length, bool colorize)
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexLexerColorizer_<T>::ColorizeExtendedTokens(const T*, vint, bool)#"
			if (length == 0) return;
			auto& state = internalState;
			const auto& definition = walker.definition;
			auto pure = definition.pure;
			vint start = state.interTokenState ? WalkOneToken(input, length, 0, colorize) : 0;
			vint offset = 0;
			ObjectString<T> joined;

			// Replay saved lookahead in token coordinates. Only the intersection with this call is visible.
			auto IncludeHistory = [&](vint& end)
			{
				if (!state.tokenText) return;
				auto previous = state.tokenText->totalLength;
				joined = JoinFragments(input + start, length - start);
				input = joined.Buffer();
				length = joined.Length();
				offset += start - previous;
				end += previous - start;
				start = 0;
				state.tokenText = nullptr;
			};
			auto Report = [&](vint end, vint id)
			{
				vint visible = (start + offset < 0) ? 0 : start + offset;
				if (colorize && end + offset > visible)
					proc.colorizeProc(proc.argument, visible, end + offset - visible, id);
			};

			while (start < length)
			{
				vint end = start;
				vint id = -1;
				if (!state.delimiterSearch)
				{
					vint previous = state.tokenText ? state.tokenText->totalLength : 0;
					if (previous == 0)
					{
						state.firstScalarLength = 0;
						if (pure->IsFinalState(state.currentState))
							state.lastFinalState = state.currentState;
					}
					for (vint i = start; i < length; i++)
					{
						char32_t scalar;
						if (walker.ReadInput(input[i], scalar) == 0) continue;
						if (state.firstScalarLength == 0)
							state.firstScalarLength = i + 1 - start;
						state.currentState = pure->Transit(scalar, state.currentState);
						if (state.currentState == -1) break;
						if (pure->IsFinalState(state.currentState))
						{
							state.lastFinalState = state.currentState;
							state.lastFinalLength = previous + (i + 1 - start);
						}
					}
					CHECK_ERROR(walker.readingLength == 0, ERROR_MESSAGE_PREFIX L"The input must contain complete UTF sequences.");
					bool complete = pure->IsDeadState(state.currentState);
					if (!complete && (state.lastFinalState != state.currentState || definition.canReachExtension[state.currentState]))
					{
						SaveFragment(input + start, length - start);
						Report(length, walker.GetRelatedToken(state.currentState));
						return;
					}

					IncludeHistory(end);
					end = start + state.lastFinalLength;
					// A zero-length checkpoint at an ordinary final state was reported by the previous call.
					bool alreadyReported = end == start && state.lastFinalState != -1 && state.lastFinalState != GetStartState();
					id = state.lastFinalState == -1 ? -1 : definition.stateTokens[state.lastFinalState];
					bool extended = definition.IsExtendedToken(id);
					if (complete)
					{
						state.currentState = GetStartState();
						if (!extended) state.lastFinalState = -1;
					}
					state.lastFinalLength = 0;
					if (alreadyReported) continue;
					if (extended)
					{
						state.delimiterSearch = typename Walker::ExtendedState(walker, state.lastFinalState, input + start, end - start);
					}
				}

				if (state.delimiterSearch)
				{
					auto search = state.delimiterSearch.Value();
					id = search.tokenId;
					bool complete = search.delimiter.Length() == 0;
					while (!complete && end < length)
					{
						complete = walker.WalkExtended(input[end++], state.lastFinalState, search);
					}
					if (!complete)
					{
						CHECK_ERROR(walker.readingLength == 0, ERROR_MESSAGE_PREFIX L"The input must contain complete UTF sequences.");
						state.delimiterSearch = std::move(search);
						if (proc.extendProc) SaveFragment(input + start, length - start);
						Report(length, id);
						return;
					}
					state.delimiterSearch.Reset();
					state.lastFinalState = -1;
					IncludeHistory(end);
				}

				if (end == start)
				{
					end += state.firstScalarLength;
					id = -1;
				}
				else if (id != -1 && proc.extendProc)
				{
					vint visibleStart = start + offset;
					RegexProcessingToken token(visibleStart < 0 ? 0 : visibleStart, end - start, id, true, nullptr);
					CallExtendProc(input + start, length - start, token);
					end = start + token.length;
					id = token.token;
					if (token.interTokenState)
					{
						state.currentState = GetStartState();
						state.lastFinalState = -1;
					}
				}
				Report(end, id);
				start = end;
			}
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		void* RegexLexerColorizer_<T>::Colorize(const T* input, vint length)
		{
			CHECK_ERROR(
				internalState.readingLength == 0,
				L"RegexLexerColorizer::Colorize(const T*, vint)#Pass(T) must complete a UTF sequence before colorizing a buffer."
			);
			if (walker.HasExtendedTokens())
			{
				ColorizeExtendedTokens(input, length, true);
			}
			else
			{
				vint index = 0;
				while (index != length)
				{
					index = WalkOneToken(input, length, index, true);
				}
			}
			return internalState.interTokenState;
		}

/***********************************************************************
Template Instantiation
***********************************************************************/

		template class RegexLexerColorizer_<wchar_t>;
		template class RegexLexerColorizer_<char8_t>;
		template class RegexLexerColorizer_<char16_t>;
		template class RegexLexerColorizer_<char32_t>;
	}
}
