#ifndef OytovSimpleLogging_hpp
#define OytovSimpleLogging_hpp

/* Optional macros
OSL_COLORFUL
OSL_DO_NOT_AUTO_INIT_COLOR_WINDOWS
OSL_NO_LOGGING

OSL_NO_VERBOSE_LOGGING
OSL_NO_DEBUG_LOGGING
OSL_NO_INFO_LOGGING
OSL_NO_WARN_LOGGING
OSL_NO_ERROR_LOGGING
OSL_NO_FATAL_LOGGING
*/

#include <iostream>
#include <chrono>
#include <ctime>
#include <iomanip>

// OSL_FILE_NAME
#ifdef __FILE_NAME__
	#define OSL_FILE_NAME __FILE_NAME__
#else
	// Todo
	#define OSL_FILE_NAME __FILE__
#endif

// OSL_LINE_NUMBER
#ifdef __LINE__
	#define OSL_LINE_NUMBER __LINE__
#else
	#define OSL_LINE_NUMBER -1
#endif

// Individual logging controls
#ifdef OSL_NO_VERBOSE_LOGGING
	#define OSL_VERBOSE true
#else
	#define OSL_VERBOSE false
#endif

#ifdef OSL_NO_DEBUG_LOGGING
	#define OSL_DEBUG true
#else
	#define OSL_DEBUG false
#endif

#ifdef OSL_NO_INFO_LOGGING
	#define OSL_INFO true
#else
	#define OSL_INFO false
#endif

#ifdef OSL_NO_WARN_LOGGING
	#define OSL_WARN true
#else
	#define OSL_WARN false
#endif

#ifdef OSL_NO_ERROR_LOGGING
	#define OSL_ERROR true
#else
	#define OSL_ERROR false
#endif

#ifdef OSL_NO_FATAL_LOGGING
	#define OSL_FATAL true
#else
	#define OSL_FATAL false
#endif

// Global logging controls
#ifdef OSL_NO_LOGGING
	#define OSL_VERBOSE true
	#define OSL_DEBUG true
	#define OSL_INFO true
	#define OSL_WARN true
	#define OSL_ERROR true
	#define OSL_FATAL true
#endif

namespace osl
{

#ifdef OSL_COLORFUL
	#if defined(_WIN32) && !defined(OSL_DO_NOT_AUTO_INIT_COLOR_WINDOWS)
		#include <cstdlib>
		static char colorInit = 0;
	#endif // _WIN32

	#define oslVerbose if (OSL_VERBOSE); else osl::BaseLogger(std::cout, "[\033[1mVERBOSE\033[22m]",    OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslDebug   if (OSL_DEBUG);   else osl::BaseLogger(std::cout, "[\033[36mDEBUG\033[39m]",     OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslInfo    if (OSL_INFO);    else osl::BaseLogger(std::cout, "[\033[1;32mINFO\033[22;39m]", OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslWarn    if (OSL_WARN);    else osl::BaseLogger(std::cout, "[\033[1;33mWARN\033[22;39m]", OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslError   if (OSL_ERROR);   else osl::BaseLogger(std::cerr, "[\033[33mERROR\033[39m]",     OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslFatal   if (OSL_FATAL);   else osl::BaseLogger(std::cerr, "[\033[31mFATAL\033[39m]",     OSL_FILE_NAME, OSL_LINE_NUMBER)
#else
	#define oslVerbose if (OSL_VERBOSE); else osl::BaseLogger(std::cout, "[VERBOSE]", OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslDebug   if (OSL_DEBUG);   else osl::BaseLogger(std::cout, "[DEBUG]",   OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslInfo    if (OSL_INFO);    else osl::BaseLogger(std::cout, "[INFO]",    OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslWarn    if (OSL_WARN);    else osl::BaseLogger(std::cout, "[WARN]",    OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslError   if (OSL_ERROR);   else osl::BaseLogger(std::cerr, "[ERROR]",   OSL_FILE_NAME, OSL_LINE_NUMBER)
	#define oslFatal   if (OSL_FATAL);   else osl::BaseLogger(std::cerr, "[FATAL]",   OSL_FILE_NAME, OSL_LINE_NUMBER)
#endif // OSL_COLORFUL

class BaseLogger {
private:
	std::ostream& os_;

public:
	BaseLogger(std::ostream& os, const char *logLevel, const char *fileName, long lineNum) : os_(os) {
		#if defined(OSL_COLORFUL) && defined(_WIN32) && !defined(OSL_DO_NOT_AUTO_INIT_COLOR_WINDOWS)
		if (colorInit == 0) {
			std::system("");
			colorInit = 1;	
		}
		#endif

		auto now = std::chrono::system_clock::now();
		auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
		std::time_t t = std::chrono::system_clock::to_time_t(now);
		std::tm local_tm = *std::localtime(&t);

		os_ << logLevel;
		os_ << '[' << fileName << ':' << lineNum << ']';
		os_ << '[' << std::put_time(&local_tm, "%H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << ms.count() << "] ";
	}

	~BaseLogger() {
		os_ << std::endl;
	}

	template <typename T>
	BaseLogger& operator<<(const T& value) {
		os_ << value;
		return *this;
	}

	BaseLogger& operator<<(std::ostream& (*manip)(std::ostream&)) {
		manip(os_);
		return *this;
	}
};

}

#endif // OytovSimpleLogging_hpp