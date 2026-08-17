#ifndef OutputStreamUtils_hpp
#define OutputStreamUtils_hpp
#include <cstdint>
#include <iostream>
#include <iomanip>

template<uint8_t flagCount = 8>
struct Flags {
public:
	template<typename T>
	Flags(T flags) {
		if constexpr (requires { static_cast<uint32_t>(flags); })
			_flags = static_cast<uint32_t>(flags);
	
		else if constexpr (requires { static_cast<uint16_t>(flags); })
			_flags = static_cast<uint16_t>(flags);

		else if constexpr (requires { static_cast<uint8_t>(flags); })
			_flags = static_cast<uint8_t>(flags);

		else
			_flags = static_cast<uint64_t>(flags);
	}

	friend std::ostream& operator<<(std::ostream& os, const Flags& flags) {
		return os << std::bitset<flagCount>(flags._flags);
	}

private:
	uint64_t _flags;
};

struct Size {
public:
	template<typename T>
	Size(T size) {
		_size = static_cast<size_t>(size);
	}

	friend std::ostream &operator<<(std::ostream &os, const Size &size){
		auto old_flags = os.flags();
		auto old_precision = os.precision();
		os << std::defaultfloat << std::setprecision(3);

		// Bytes
		if (size._size < 1 << 10) {
			os << size._size << " B";
		}

		// Kibi Bytes
		else if (size._size < 1 << 20) {
			double KiB = (double)size._size / (1 << 10);
			os << KiB << " KiB";
		}

		// Mebi Bytes
		else {
			double MiB = (double)size._size / (1 << 20);
			os << MiB << " MiB";
		}

		os.flags(old_flags);
		os.precision(old_precision);
		return os;
	}

private:
	size_t _size;
};

#endif // OutputStreamUtils_hpp