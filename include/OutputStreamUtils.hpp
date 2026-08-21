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

	friend std::ostream& operator<<(std::ostream& os, const Size& size) {
		const auto oldFlags     = os.flags();
		const auto oldPrecision = os.precision();
		os << std::fixed;

		constexpr std::size_t KiB = 1 << 10;
		constexpr std::size_t MiB = 1 << 20;

		// Bytes
		if (size._size < KiB) {
			os << size._size << " B";
		}

		// KiB
		else if (size._size < MiB) {
			const double value = static_cast<double>(size._size) / KiB;

			if (value < 10.0) {
				os << std::setprecision(2) << value;
			}
			else if (value < 100.0) {
				os << std::setprecision(1) << value;
			}
			else {
				os << std::setprecision(0) << std::round(value);
			}

			os << " KiB";
		}

		// MiB and larger
		else {
			const double value = static_cast<double>(size._size) / MiB;

			if (value < 10.0) {
				os << std::setprecision(2) << value;
			}
			else if (value < 100.0) {
				os << std::setprecision(1) << value;
			}
			else {
				os << std::setprecision(0) << std::round(value);
			}

			os << " MiB";
		}

		os.flags(oldFlags);
		os.precision(oldPrecision);

		return os;
	}

private:
	size_t _size;
};

#endif // OutputStreamUtils_hpp