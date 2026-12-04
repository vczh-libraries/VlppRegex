/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexLexerWalker.h"

namespace vl
{
	namespace regex
	{
		using namespace collections;

/***********************************************************************
RegexTokens_<T>
***********************************************************************/

		template<typename T>
		class RegexTokenEnumerator : public Object, public IEnumerator<RegexToken_<T>>
		{
		protected:
			RegexToken_<T>			token;
			vint					index = -1;

			RegexLexerWalker_<T>	walker;
			const T*				start;
			const T*				end;
			vint					codeIndex;
			RegexProc_<T>			proc;

			const T*				reading;
			vint					rowStart = 0;
			vint					columnStart = 0;
			bool					cacheAvailable = false;
			RegexToken_<T>			cacheToken;

			// Return whether the caller's extendProc may process this token.
			bool ReadToken(RegexProcessingToken& result)const
			{
#define ERROR_MESSAGE_PREFIX L"vl::regex::RegexTokenEnumerator<T>::ReadToken(RegexProcessingToken&)#"
				vint state = walker.GetStartState();
				result.token = walker.GetFinalToken(state);
				vint lastFinalState = result.token == -1 ? -1 : state;
				vint prefixLength = 0;
				vint firstScalarLength = 0;
				vint available = end - reading;
				for (vint i = 0; i < available && reading[i]; i++)
				{
					vint previousState = state;
					vint id;
					bool finalState, previousTokenStop;
					walker.WalkDFA(reading[i], state, id, finalState, previousTokenStop);
					if (walker.readingLength != 0) continue;
					if (firstScalarLength == 0) firstScalarLength = i + 1;
					if (previousTokenStop)
					{
						// The stopping scalar belongs to lookahead, even if it restarted the DFA.
						state = previousState;
						break;
					}
					prefixLength = i + 1;
					if (finalState)
					{
						lastFinalState = state;
						result.token = id;
						result.length = prefixLength;
					}
				}
				CHECK_ERROR(walker.readingLength == 0, ERROR_MESSAGE_PREFIX L"The input must contain complete UTF sequences.");

				if (lastFinalState != -1)
				{
					bool complete = true;
					if (walker.IsExtendedFinalState(lastFinalState))
					{
						typename RegexLexerWalker_<T>::ExtendedState search(walker, lastFinalState, reading, result.length);
						complete = search.delimiter.Length() == 0;
						while (!complete && result.length < available)
						{
							complete = walker.WalkExtended(reading[result.length++], lastFinalState, search);
						}
						CHECK_ERROR(walker.readingLength == 0, ERROR_MESSAGE_PREFIX L"The input must contain complete UTF sequences.");
					}
					if (complete && result.length > 0) return true;
				}
				else if (prefixLength > 0)
				{
					result.token = walker.GetRelatedToken(state);
					if (result.token != -1)
					{
						result.length = prefixLength;
						result.completeToken = false;
						return !walker.definition.IsExtendedToken(result.token);
					}
				}

				result.token = -1;
				result.length = firstScalarLength;
				return false;
#undef ERROR_MESSAGE_PREFIX
			}

		public:
			RegexTokenEnumerator(const RegexTokenEnumerator& enumerator)
				: token(enumerator.token)
				, index(enumerator.index)
				, walker(enumerator.walker)
				, start(enumerator.start)
				, end(enumerator.end)
				, codeIndex(enumerator.codeIndex)
				, proc(enumerator.proc)
				, reading(enumerator.reading)
				, rowStart(enumerator.rowStart)
				, columnStart(enumerator.columnStart)
				, cacheAvailable(enumerator.cacheAvailable)
				, cacheToken(enumerator.cacheToken)
			{
			}

			RegexTokenEnumerator(const RegexLexerDefinitionRef& _definition, const ObjectString<T>& code, vint _codeIndex, RegexProc_<T> _proc)
				: walker(_definition)
				, start(code.Buffer())
				, end(start + code.Length())
				, codeIndex(_codeIndex)
				, proc(_proc)
				, reading(start)
			{
			}

			IEnumerator<RegexToken_<T>>* Clone()const
			{
				return new RegexTokenEnumerator<T>(*this);
			}

			const RegexToken_<T>& Current()const
			{
				return token;
			}

			vint Index()const
			{
				return index;
			}

			bool Next()
			{
				if (!cacheAvailable && !*reading) return false;
				if (cacheAvailable)
				{
					token = cacheToken;
					cacheAvailable = false;
				}
				else
				{
					token.reading = reading;
					token.start = 0;
					token.length = 0;
					token.token = -2;
					token.completeToken = true;
				}

				token.rowStart = rowStart;
				token.columnStart = columnStart;
				token.rowEnd = rowStart;
				token.columnEnd = columnStart;
				token.codeIndex = codeIndex;

				while (*reading)
				{
					RegexProcessingToken result(reading - start, 0, -1, true, nullptr);
					bool canExtend = ReadToken(result);
					if (canExtend && proc.extendProc)
					{
						proc.extendProc(proc.argument, reading, -1, true, result);
#if _DEBUG
						CHECK_ERROR(result.interTokenState == nullptr, L"RegexTokenEnumerator::Next()#The extendProc is only allowed to create interTokenState in RegexLexerColorizer.");
#endif
					}

					if (token.token == -2)
					{
						token.start = result.start;
						token.length = result.length;
						token.token = result.token;
						token.completeToken = result.completeToken;
					}
					else if (token.token == -1 && result.token == -1)
					{
						token.length += result.length;
					}
					else
					{
						cacheAvailable = true;
						cacheToken.reading = reading;
						cacheToken.start = result.start;
						cacheToken.length = result.length;
						cacheToken.codeIndex = codeIndex;
						cacheToken.token = result.token;
						cacheToken.completeToken = result.completeToken;
					}
					reading += result.length;

					if (cacheAvailable)
					{
						break;
					}
				}

				index++;

				for (vint i = 0; i < token.length; i++)
				{
					token.rowEnd = rowStart;
					token.columnEnd = columnStart;
					if (token.reading[i] == L'\n')
					{
						rowStart++;
						columnStart = 0;
					}
					else
					{
						columnStart++;
					}
				}
				return true;
			}

			void Reset()
			{
				index = -1;
				reading = start;
				cacheAvailable = false;
			}

			void ReadToEnd(List<RegexToken_<T>>& tokens, bool(*discard)(vint))
			{
				while (Next())
				{
					if (!discard(token.token))
					{
						tokens.Add(token);
					}
				}
			}
		};

		template<typename T>
		RegexTokens_<T>::RegexTokens_(const RegexLexerDefinitionRef& _definition, const ObjectString<T>& _code, vint _codeIndex, RegexProc_<T> _proc)
			:definition(_definition)
			, code(_code)
			, codeIndex(_codeIndex)
			, proc(_proc)
		{
		}

		template<typename T>
		RegexTokens_<T>::RegexTokens_(const RegexTokens_<T>& tokens)
			:definition(tokens.definition)
			, code(tokens.code)
			, codeIndex(tokens.codeIndex)
			, proc(tokens.proc)
		{
		}

		template<typename T>
		IEnumerator<RegexToken_<T>>* RegexTokens_<T>::CreateEnumerator() const
		{
			return new RegexTokenEnumerator<T>(definition, code, codeIndex, proc);
		}

		bool DefaultDiscard(vint token)
		{
			return false;
		}

		template<typename T>
		void RegexTokens_<T>::ReadToEnd(collections::List<RegexToken_<T>>& tokens, bool(*discard)(vint))const
		{
			if (discard == 0)
			{
				discard = &DefaultDiscard;
			}
			RegexTokenEnumerator<T>(definition, code, codeIndex, proc).ReadToEnd(tokens, discard);
		}
	}

/***********************************************************************
Template Instantiation
***********************************************************************/

	namespace regex
	{
		template class RegexTokens_<wchar_t>;
		template class RegexTokens_<char8_t>;
		template class RegexTokens_<char16_t>;
		template class RegexTokens_<char32_t>;
	}
}
