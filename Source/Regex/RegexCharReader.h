/***********************************************************************
Author: Zihan Chen (vczh)
Licensed under https://github.com/vczh-libraries/License
***********************************************************************/

#ifndef VCZH_REGEX_REGEXCHARREADER
#define VCZH_REGEX_REGEXCHARREADER

#include <Vlpp.h>

namespace vl
{
	namespace regex_internal
	{
		// Read one scalar from a nonempty bounded range and return its width in source units.
		template<typename T>
		vint ReadScalar(const T* input, vint length, char32_t& scalar)
		{
#define ERROR_MESSAGE_PREFIX L"vl::regex_internal::ReadScalar(const T*, vint, char32_t&)#"
			scalar = static_cast<char32_t>(*input);
			if constexpr (!std::is_same_v<T, char32_t>)
			{
				if (scalar >= 0x80)
				{
					vint size = encoding::UtfConversion<T>::To32(input, length, scalar);
					CHECK_ERROR(size > 0, ERROR_MESSAGE_PREFIX L"The input must contain valid, complete UTF sequences.");
					return size;
				}
			}
			return 1;
#undef ERROR_MESSAGE_PREFIX
		}

		template<typename T>
		struct CharReader
		{
		private:
			encoding::UtfStringToStringReader<T, char32_t>	reader;
			const T*										input;

		public:
			CharReader(const T* _input)
				: reader(_input)
				, input(_input)
			{
			}

			const T* Reading() { return input + reader.SourceCluster().index; }
			vint Index() { return reader.SourceCluster().index; }

			char32_t Read()
			{
				return reader.Read();
			}
		};

		template<>
		struct CharReader<char32_t>
		{
		private:
			const char32_t*						input;
			vint								index = 0;
			bool								finished = false;
		public:
			CharReader(const char32_t* _input)
				: input(_input)
			{
			}

			char32_t Read()
			{
				if (finished) return 0;
				if (auto c = input[index])
				{
					index++;
					return c;
				}
				else
				{
					finished = true;
					return 0;
				}
			}

			const char32_t* Reading() { return input + Index(); }
			vint Index() { return finished ? index : index - 1; }
		};
	}
}

#endif
