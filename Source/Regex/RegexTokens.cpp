/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexTokens.h"
#include "RegexPure.h"

namespace vl
{
	namespace regex_internal
	{
/***********************************************************************
DelimiterSearch
***********************************************************************/

		template<typename T>
		vint AdvanceDelimiterPrefix(const T* text, const collections::Array<vint>& prefixes, vint matched, T unit)
		{
			while (matched > 0 && text[matched] != unit) matched = prefixes[matched - 1];
			return text[matched] == unit ? matched + 1 : matched;
		}

		template<typename T>
		DelimiterSearch<T>::DelimiterSearch(vint id, const ObjectString<T>& text)
			: tokenId(id), delimiter(text)
		{
			if (text.Length() > 0)
			{
				auto prefixes = Ptr(new collections::Array<vint>(text.Length()));
				auto& table = *prefixes.Obj();
				table[0] = 0;
				for (vint i = 1; i < text.Length(); i++)
				{
					table[i] = AdvanceDelimiterPrefix(text.Buffer(), table, table[i - 1], text[i]);
				}
				prefixLengths = prefixes;
			}
		}

		template<typename T>
		vint DelimiterSearch<T>::Read(const T* input, vint length)
		{
			if (delimiter.Length() == 0) return 0;
			for (vint i = 0; i < length; i++)
			{
				matchedPrefixLength = AdvanceDelimiterPrefix(delimiter.Buffer(), *prefixLengths.Obj(), matchedPrefixLength, input[i]);
				if (matchedPrefixLength == delimiter.Length()) return i + 1;
			}
			return -1;
		}
	}

	namespace regex
	{
		using namespace collections;
		using namespace regex_internal;

/***********************************************************************
RegexTokens_<T>
***********************************************************************/

		template<typename T>
		class RegexTokenEnumerator : public Object, public IEnumerator<RegexToken_<T>>
		{
		protected:
			RegexToken_<T>			token;
			vint					index = -1;

			RegexLexerDefinitionRef	definition;
			const T*				start;
			const T*				end;
			vint					codeIndex;
			RegexProc_<T>			proc;

			const T*				reading;
			vint					rowStart = 0;
			vint					columnStart = 0;
			bool					cacheAvailable = false;
			RegexToken_<T>			cacheToken;

		public:
			RegexTokenEnumerator(const RegexTokenEnumerator& enumerator)
				: token(enumerator.token)
				, index(enumerator.index)
				, definition(enumerator.definition)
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
				:index(-1)
				, definition(_definition)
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

				PureResult result;
				while (*reading)
				{
					vint id = -1;
					bool completeToken = true;
					if (definition.pure->MatchHead(reading, start, result))
					{
						id = definition.stateTokens[result.finalState];
						if (definition.IsExtendedToken(id))
						{
							DelimiterSearch<T> search(id, definition.GetExtendedTokenPostfix<T>(id, reading, result.length));
							auto body = reading + result.length;
							auto consumed = search.Read(body, end - body);
							if (consumed == -1 || result.length + consumed == 0) id = -1;
							else result.length += consumed;
						}
					}
					else if (result.terminateState != -1)
					{
						vint state = definition.pure->GetRelatedFinalState(result.terminateState);
						if (state != -1)
						{
							id = definition.stateTokens[state];
							completeToken = false;
						}
					}

					if (id == -1)
					{
						encoding::UtfStringRangeToStringRangeReader<T, char32_t> reader(reading, end - reading);
						reader.Read();
						result.length = reader.SourceCluster().size;
						CHECK_ERROR(result.length > 0, L"RegexTokenEnumerator::Next()#The input must contain valid, complete UTF sequences.");
					}
					else if (proc.extendProc && (completeToken || !definition.IsExtendedToken(id)))
					{
						RegexProcessingToken token(result.start, result.length, id, completeToken, nullptr);
						proc.extendProc(proc.argument, reading, -1, true, token);
#if _DEBUG
						CHECK_ERROR(token.interTokenState == nullptr, L"RegexTokenEnumerator::Next()#The extendProc is only allowed to create interTokenState in RegexLexerColorizer.");
#endif
						result.length = token.length;
						id = token.token;
						completeToken = token.completeToken;
					}

					if (token.token == -2)
					{
						token.start = result.start;
						token.length = result.length;
						token.token = id;
						token.completeToken = completeToken;
					}
					else if (token.token == id && id == -1)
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
						cacheToken.token = id;
						cacheToken.completeToken = completeToken;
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

	namespace regex_internal
	{
		template struct DelimiterSearch<wchar_t>;
		template struct DelimiterSearch<char8_t>;
		template struct DelimiterSearch<char16_t>;
		template struct DelimiterSearch<char32_t>;
	}

	namespace regex
	{
		template class RegexTokens_<wchar_t>;
		template class RegexTokens_<char8_t>;
		template class RegexTokens_<char16_t>;
		template class RegexTokens_<char32_t>;
	}
}
