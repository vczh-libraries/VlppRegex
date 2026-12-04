/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#include "RegexLexer.h"
#include "./AST/RegexExpression.h"
#include "RegexPure.h"
#include <VlppOS.h>

namespace vl
{
	namespace regex_internal
	{
		extern void ReadInt(stream::IStream& inputStream, vint& value);
		extern void ReadInts(stream::IStream& inputStream, vint count, vint* values);
		extern void ReadBools(stream::IStream& inputStream, vint count, bool* values);
		extern void WriteInt(stream::IStream& outputStream, vint value);
		extern void WriteInts(stream::IStream& outputStream, vint count, vint* values);
		extern void WriteBools(stream::IStream& outputStream, vint count, bool* values);
	}

	namespace regex
	{
		using namespace collections;
		using namespace regex_internal;

/***********************************************************************
RegexLexerDefinition
***********************************************************************/

		template<typename TTo, typename TFrom>
		ObjectString<TTo> LexerString(const ObjectString<TFrom>& text)
		{
			if constexpr (std::is_same_v<TFrom, TTo>)
				return text;
			else
				return ConvertUtfString<TFrom, TTo>(text);
		}

		template<typename T>
		RegexLexerDefinition<T>::~RegexLexerDefinition()
		{
			delete pure;
		}

		template<typename T>
		bool RegexLexerDefinition<T>::IsExtendedToken(vint id)const
		{
			return 0 <= id && id < extensions.Count() && extensions[id];
		}

		template<typename T>
		bool RegexLexerDefinition<T>::IsExtendedFinalState(vint state)const
		{
			return pure->IsFinalState(state) && IsExtendedToken(stateTokens[state]);
		}

		template<typename T>
		ObjectString<T> RegexLexerDefinition<T>::GetExtendedTokenPostfix(vint id, const ObjectString<T>& opener)const
		{
			const auto& token = extensions[id].Value();
			auto match = token.regex->MatchHead(opener);
			return regex_replacer::FormatRegexMatch(*token.regex.Obj(), *match.Obj(), token.replacer);
		}

		template<typename T>
		RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<T>& source)
			: pure(source.pure)
			, stateTokens(source.stateTokens)
			, canReachExtension(source.canReachExtension)
			, definition(&source)
		{
		}

		bool RegexLexerDefinitionRef::IsExtendedToken(vint id)const
		{
			if (canReachExtension.Count() == 0) return false;
			bool result = false;
			definition.Apply([&](auto source) { result = source->IsExtendedToken(id); });
			return result;
		}

		bool RegexLexerDefinitionRef::IsExtendedFinalState(vint state)const
		{
			bool result = false;
			definition.Apply([&](auto source) { result = source->IsExtendedFinalState(state); });
			return result;
		}

		template<typename TResult, typename TInput>
		ObjectString<TResult> RegexLexerDefinitionRef::GetExtendedTokenPostfix(vint id, const TInput* opener, vint length)const
		{
			auto text = ObjectString<TInput>::CopyFrom(opener, length);
			ObjectString<TResult> result;
			definition.Apply([&]<typename U>(const RegexLexerDefinition<U>* source)
			{
				result = LexerString<TResult>(source->GetExtendedTokenPostfix(id, LexerString<U>(text)));
			});
			return result;
		}

/***********************************************************************
RegexLexer_<T> (Serialization)
***********************************************************************/

		template<typename T>
		RegexLexer_<T>::RegexLexer_(stream::IStream& inputStream)
		{
			definition.pure = new PureInterpretor(inputStream);
			vint count = 0;
			ReadInt(inputStream, count);
			definition.stateTokens.Resize(count);
			if (count > 0)
			{
				ReadInts(inputStream, count, &definition.stateTokens[0]);
			}
			ReadInt(inputStream, count);
			stream::internal::ContextFreeReader reader(inputStream);
			for (vint i = 0; i < count; i++)
			{
				vint id;
				ReadInt(inputStream, id);
				RegexTokenDefinition_<T> tokenDefinition;
				reader << tokenDefinition.tokenRegex << tokenDefinition.trailingReplacer;
				auto regex = ParseRegexExpression(LexerString<char32_t>(tokenDefinition.tokenRegex));
				CompileExtension(id, tokenDefinition, regex->Merge());
			}
			if (definition.extensions.Count())
			{
				definition.canReachExtension.Resize(definition.stateTokens.Count());
				ReadBools(inputStream, definition.canReachExtension.Count(), &definition.canReachExtension[0]);
			}
		}

		template<typename T>
		void RegexLexer_<T>::Serialize(stream::IStream& outputStream)
		{
			definition.pure->Serialize(outputStream);
			WriteInt(outputStream, definition.stateTokens.Count());
			if (definition.stateTokens.Count() > 0)
			{
				WriteInts(outputStream, definition.stateTokens.Count(), &definition.stateTokens[0]);
			}
			WriteInt(outputStream, From(definition.extensions).Where([](const auto& entry) { return (bool)entry; }).Count());
			stream::internal::ContextFreeWriter writer(outputStream);
			for (auto [entry, id] : indexed(definition.extensions))
			{
				if (!entry) continue;
				auto tokenDefinition = entry.Value().definition;
				WriteInt(outputStream, id);
				writer << tokenDefinition.tokenRegex << tokenDefinition.trailingReplacer;
			}
			if (definition.extensions.Count())
			{
				WriteBools(outputStream, definition.canReachExtension.Count(), &definition.canReachExtension[0]);
			}
		}

/***********************************************************************
RegexLexer_<T>
***********************************************************************/

		template<typename T>
		RegexLexer_<T>::RegexLexer_(const collections::IEnumerable<ObjectString<T>>& tokens)
		{
			Initialize(From(tokens).Select([](const ObjectString<T>& code) { return RegexTokenDefinition_<T>{ code, {} }; }));
		}

		template<typename T>
		RegexLexer_<T>::RegexLexer_(const collections::IEnumerable<RegexTokenDefinition_<T>>& tokens)
		{
			Initialize(tokens);
		}

		template<typename T>
		void RegexLexer_<T>::CompileExtension(vint id, const RegexTokenDefinition_<T>& tokenDefinition, Ptr<Expression> opener)
		{
			if (!opener->CanTreatAsPure())
			{
				throw RegexException(L"An extended lexer token only allows capture extensions.", LexerString<char32_t>(tokenDefinition.tokenRegex), -1);
			}
			// The DFA may prefer a longer alternative than a rich prefix match.
			auto whole = Ptr(new SequenceExpression);
			whole->left = opener;
			whole->right = Ptr(new EndExpression);
			typename RegexLexerDefinition<T>::ExtendedToken token{ tokenDefinition, Ptr(new Regex_<T>(whole, false)), regex_replacer::ParseReplacerExpression(tokenDefinition.trailingReplacer) };
			while (definition.extensions.Count() <= id) definition.extensions.Add({});
			definition.extensions[id] = std::move(token);
		}

		template<typename T>
		void RegexLexer_<T>::Initialize(const collections::IEnumerable<RegexTokenDefinition_<T>>& tokens)
		{
			// Build DFA for all tokens
			List<Ptr<Expression>> expressions;
			List<Ptr<Automaton>> dfas;
			CharRange::List subsets;
			for (auto&& tokenDefinition : tokens)
			{
				auto code = LexerString<char32_t>(tokenDefinition.tokenRegex);
				auto regex = ParseRegexExpression(code);
				auto expression = regex->Merge();
				if (tokenDefinition.trailingReplacer.Length() > 0)
				{
					CompileExtension(expressions.Count(), tokenDefinition, regex->Merge());
				}
				else if (!expression->HasNoExtension())
				{
					throw RegexException(L"A pure lexer token cannot contain regex extensions.", code, -1);
				}
				expression->CollectCharSet(subsets);
				expressions.Add(expression);
			}
			vint emptyOpener = -1;
			for (vint i = 0; i < expressions.Count(); i++)
			{
				Dictionary<State*, State*> nfaStateMap;
				Group<State*, State*> dfaStateMap;
				expressions[i]->ApplyCharSet(subsets);
				auto eNfa = expressions[i]->GenerateEpsilonNfa();
				auto nfa = EpsilonNfaToNfa(eNfa, PureEpsilonChecker, nfaStateMap);
				if (emptyOpener == -1 && nfa->startState->finalState) emptyOpener = i;
				auto dfa = NfaToDfa(nfa, dfaStateMap);
				dfas.Add(dfa);
			}

			// Mark all states in DFAs
			// TODO: (enumerable) foreach
			for (vint i = 0; i < dfas.Count(); i++)
			{
				Ptr<Automaton> dfa = dfas[i];
				// TODO: (enumerable) foreach
				for (vint j = 0; j < dfa->states.Count(); j++)
				{
					if (dfa->states[j]->finalState)
					{
						dfa->states[j]->userData = (void*)i;
					}
					else
					{
						dfa->states[j]->userData = (void*)dfas.Count();
					}
				}
			}

			// Connect all DFAs to an e-NFA
			auto bigEnfa = Ptr(new Automaton);
			// TODO: (enumerable) foreach
			for (vint i = 0; i < dfas.Count(); i++)
			{
				CopyFrom(bigEnfa->states, dfas[i]->states, true);
				CopyFrom(bigEnfa->transitions, dfas[i]->transitions, true);
			}
			bigEnfa->startState = bigEnfa->NewState();
			// TODO: (enumerable) foreach
			for (vint i = 0; i < dfas.Count(); i++)
			{
				bigEnfa->NewEpsilon(bigEnfa->startState, dfas[i]->startState);
			}

			// Build a single DFA out of the e-NFA
			Dictionary<State*, State*> nfaStateMap;
			Group<State*, State*> dfaStateMap;
			auto bigNfa = EpsilonNfaToNfa(bigEnfa, PureEpsilonChecker, nfaStateMap);
			// TODO: (enumerable) foreach on dictionary
			for (vint i = 0; i < nfaStateMap.Keys().Count(); i++)
			{
				void* userData = nfaStateMap.Values().Get(i)->userData;
				nfaStateMap.Keys()[i]->userData = userData;
			}
			auto bigDfa = NfaToDfa(bigNfa, dfaStateMap);
			// TODO: (enumerable) foreach on group
			for (vint i = 0; i < dfaStateMap.Keys().Count(); i++)
			{
				void* userData = dfaStateMap.GetByIndex(i).Get(0)->userData;
				for (vint j = 1; j < dfaStateMap.GetByIndex(i).Count(); j++)
				{
					void* newData = dfaStateMap.GetByIndex(i).Get(j)->userData;
					if (userData > newData)
					{
						userData = newData;
					}
				}
				dfaStateMap.Keys()[i]->userData = userData;
			}

			// Build state machine
			// DFA conversion marks destinations of transitions. A nullable extended opener can also
			// accept at the initial state and consume input through its trailing delimiter.
			if (definition.IsExtendedToken(emptyOpener))
			{
				bigDfa->startState->finalState = true;
				bigDfa->startState->userData = (void*)emptyOpener;
			}
			definition.pure = new PureInterpretor(bigDfa, subsets);
			definition.stateTokens.Resize(bigDfa->states.Count());
			for (vint i = 0; i < definition.stateTokens.Count(); i++)
			{
				void* userData = bigDfa->states[i]->userData;
				definition.stateTokens[i] = (vint)userData;
			}

			// An ordinary accepting state can report its fragment immediately once every extended opener is out of reach.
			if (definition.extensions.Count())
			{
				Dictionary<State*, vint> indices;
				List<State*> pending;
				definition.canReachExtension.Resize(definition.stateTokens.Count());
				for (auto [state, i] : indexed(bigDfa->states))
				{
					indices.Add(state.Obj(), i);
					definition.canReachExtension[i] = definition.IsExtendedFinalState(i);
					if (definition.canReachExtension[i]) pending.Add(state.Obj());
				}
				for (vint i = 0; i < pending.Count(); i++)
				{
					for (auto edge : pending[i]->inputs)
					{
						vint from = indices[edge->source];
						if (definition.canReachExtension[from]) continue;
						definition.canReachExtension[from] = true;
						pending.Add(edge->source);
					}
				}
			}
		}

		template<typename T>
		RegexLexerDefinitionRef RegexLexer_<T>::BorrowDefinition()const
		{
			definition.pure->PrepareForRelatedFinalStateTable();
			return definition;
		}

		template<typename T>
		template<typename TInput>
		RegexTokens_<TInput> RegexLexer_<T>::Parse(const ObjectString<TInput>& code, RegexProc_<TInput> proc, vint codeIndex)const
		{
			code.Buffer();
			return RegexTokens_<TInput>(BorrowDefinition(), code, codeIndex, proc);
		}

		template<typename T>
		template<typename TInput>
		RegexTokens_<TInput> RegexLexer_<T>::Parse(const TInput* code, RegexProc_<TInput> proc, vint codeIndex)const
		{
			return Parse<TInput>(ObjectString<TInput>(code), proc, codeIndex);
		}

		template<typename T>
		template<typename TInput>
		RegexLexerWalker_<TInput> RegexLexer_<T>::Walk()const
		{
			return RegexLexerWalker_<TInput>(BorrowDefinition());
		}

		template<typename T>
		RegexLexerWalker_<wchar_t> RegexLexer_<T>::Walk()const
		{
			return Walk<wchar_t>();
		}

		template<typename T>
		template<typename TInput>
		RegexLexerColorizer_<TInput> RegexLexer_<T>::Colorize(RegexProc_<TInput> proc)const
		{
			return RegexLexerColorizer_<TInput>(Walk<TInput>(), proc);
		}

/***********************************************************************
Template Instantiation
***********************************************************************/

		template struct RegexLexerDefinition<wchar_t>;
		template struct RegexLexerDefinition<char8_t>;
		template struct RegexLexerDefinition<char16_t>;
		template struct RegexLexerDefinition<char32_t>;

		template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<wchar_t>&);
		template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char8_t>&);
		template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char16_t>&);
		template RegexLexerDefinitionRef::RegexLexerDefinitionRef(const RegexLexerDefinition<char32_t>&);

		template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, wchar_t>(vint, const wchar_t*, vint)const;
		template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char8_t>(vint, const char8_t*, vint)const;
		template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char16_t>(vint, const char16_t*, vint)const;
		template ObjectString<wchar_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<wchar_t, char32_t>(vint, const char32_t*, vint)const;

		template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, wchar_t>(vint, const wchar_t*, vint)const;
		template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char8_t>(vint, const char8_t*, vint)const;
		template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char16_t>(vint, const char16_t*, vint)const;
		template ObjectString<char8_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char8_t, char32_t>(vint, const char32_t*, vint)const;

		template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, wchar_t>(vint, const wchar_t*, vint)const;
		template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char8_t>(vint, const char8_t*, vint)const;
		template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char16_t>(vint, const char16_t*, vint)const;
		template ObjectString<char16_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char16_t, char32_t>(vint, const char32_t*, vint)const;

		template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, wchar_t>(vint, const wchar_t*, vint)const;
		template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char8_t>(vint, const char8_t*, vint)const;
		template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char16_t>(vint, const char16_t*, vint)const;
		template ObjectString<char32_t> RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t, char32_t>(vint, const char32_t*, vint)const;

		template RegexTokens_<wchar_t>			RegexLexer_<wchar_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		template RegexTokens_<wchar_t>			RegexLexer_<wchar_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		template RegexLexerWalker_<wchar_t>		RegexLexer_<wchar_t>::Walk<wchar_t>()const;
		template RegexLexerColorizer_<wchar_t>	RegexLexer_<wchar_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		template RegexTokens_<char8_t>			RegexLexer_<wchar_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		template RegexTokens_<char8_t>			RegexLexer_<wchar_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		template RegexLexerWalker_<char8_t>		RegexLexer_<wchar_t>::Walk<char8_t>()const;
		template RegexLexerColorizer_<char8_t>	RegexLexer_<wchar_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		template RegexTokens_<char16_t>			RegexLexer_<wchar_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		template RegexTokens_<char16_t>			RegexLexer_<wchar_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		template RegexLexerWalker_<char16_t>	RegexLexer_<wchar_t>::Walk<char16_t>()const;
		template RegexLexerColorizer_<char16_t>	RegexLexer_<wchar_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		template RegexTokens_<char32_t>			RegexLexer_<wchar_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		template RegexTokens_<char32_t>			RegexLexer_<wchar_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		template RegexLexerWalker_<char32_t>	RegexLexer_<wchar_t>::Walk<char32_t>()const;
		template RegexLexerColorizer_<char32_t>	RegexLexer_<wchar_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		template RegexTokens_<wchar_t>			RegexLexer_<char8_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		template RegexTokens_<wchar_t>			RegexLexer_<char8_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		template RegexLexerWalker_<wchar_t>		RegexLexer_<char8_t>::Walk<wchar_t>()const;
		template RegexLexerColorizer_<wchar_t>	RegexLexer_<char8_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		template RegexTokens_<char8_t>			RegexLexer_<char8_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		template RegexTokens_<char8_t>			RegexLexer_<char8_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		template RegexLexerWalker_<char8_t>		RegexLexer_<char8_t>::Walk<char8_t>()const;
		template RegexLexerColorizer_<char8_t>	RegexLexer_<char8_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		template RegexTokens_<char16_t>			RegexLexer_<char8_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		template RegexTokens_<char16_t>			RegexLexer_<char8_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		template RegexLexerWalker_<char16_t>	RegexLexer_<char8_t>::Walk<char16_t>()const;
		template RegexLexerColorizer_<char16_t>	RegexLexer_<char8_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		template RegexTokens_<char32_t>			RegexLexer_<char8_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		template RegexTokens_<char32_t>			RegexLexer_<char8_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		template RegexLexerWalker_<char32_t>	RegexLexer_<char8_t>::Walk<char32_t>()const;
		template RegexLexerColorizer_<char32_t>	RegexLexer_<char8_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		template RegexTokens_<wchar_t>			RegexLexer_<char16_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		template RegexTokens_<wchar_t>			RegexLexer_<char16_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		template RegexLexerWalker_<wchar_t>		RegexLexer_<char16_t>::Walk<wchar_t>()const;
		template RegexLexerColorizer_<wchar_t>	RegexLexer_<char16_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		template RegexTokens_<char8_t>			RegexLexer_<char16_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		template RegexTokens_<char8_t>			RegexLexer_<char16_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		template RegexLexerWalker_<char8_t>		RegexLexer_<char16_t>::Walk<char8_t>()const;
		template RegexLexerColorizer_<char8_t>	RegexLexer_<char16_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		template RegexTokens_<char16_t>			RegexLexer_<char16_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		template RegexTokens_<char16_t>			RegexLexer_<char16_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		template RegexLexerWalker_<char16_t>	RegexLexer_<char16_t>::Walk<char16_t>()const;
		template RegexLexerColorizer_<char16_t>	RegexLexer_<char16_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		template RegexTokens_<char32_t>			RegexLexer_<char16_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		template RegexTokens_<char32_t>			RegexLexer_<char16_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		template RegexLexerWalker_<char32_t>	RegexLexer_<char16_t>::Walk<char32_t>()const;
		template RegexLexerColorizer_<char32_t>	RegexLexer_<char16_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		template RegexTokens_<wchar_t>			RegexLexer_<char32_t>::Parse<wchar_t>(const ObjectString<wchar_t>&, RegexProc_<wchar_t>, vint)const;
		template RegexTokens_<wchar_t>			RegexLexer_<char32_t>::Parse<wchar_t>(const wchar_t*, RegexProc_<wchar_t>, vint)const;
		template RegexLexerWalker_<wchar_t>		RegexLexer_<char32_t>::Walk<wchar_t>()const;
		template RegexLexerColorizer_<wchar_t>	RegexLexer_<char32_t>::Colorize<wchar_t>(RegexProc_<wchar_t>)const;

		template RegexTokens_<char8_t>			RegexLexer_<char32_t>::Parse<char8_t>(const ObjectString<char8_t>&, RegexProc_<char8_t>, vint)const;
		template RegexTokens_<char8_t>			RegexLexer_<char32_t>::Parse<char8_t>(const char8_t*, RegexProc_<char8_t>, vint)const;
		template RegexLexerWalker_<char8_t>		RegexLexer_<char32_t>::Walk<char8_t>()const;
		template RegexLexerColorizer_<char8_t>	RegexLexer_<char32_t>::Colorize<char8_t>(RegexProc_<char8_t>)const;

		template RegexTokens_<char16_t>			RegexLexer_<char32_t>::Parse<char16_t>(const ObjectString<char16_t>&, RegexProc_<char16_t>, vint)const;
		template RegexTokens_<char16_t>			RegexLexer_<char32_t>::Parse<char16_t>(const char16_t*, RegexProc_<char16_t>, vint)const;
		template RegexLexerWalker_<char16_t>	RegexLexer_<char32_t>::Walk<char16_t>()const;
		template RegexLexerColorizer_<char16_t>	RegexLexer_<char32_t>::Colorize<char16_t>(RegexProc_<char16_t>)const;

		template RegexTokens_<char32_t>			RegexLexer_<char32_t>::Parse<char32_t>(const ObjectString<char32_t>&, RegexProc_<char32_t>, vint)const;
		template RegexTokens_<char32_t>			RegexLexer_<char32_t>::Parse<char32_t>(const char32_t*, RegexProc_<char32_t>, vint)const;
		template RegexLexerWalker_<char32_t>	RegexLexer_<char32_t>::Walk<char32_t>()const;
		template RegexLexerColorizer_<char32_t>	RegexLexer_<char32_t>::Colorize<char32_t>(RegexProc_<char32_t>)const;

		template class RegexLexer_<wchar_t>;
		template class RegexLexer_<char8_t>;
		template class RegexLexer_<char16_t>;
		template class RegexLexer_<char32_t>;
	}
}
