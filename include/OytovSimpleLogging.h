#ifndef OytovSimpleLogging_h
#define OytovSimpleLogging_h
#include <stdio.h>

#ifdef __FILE_NAME__
#define OSL_FILE_NAME __FILE_NAME__
#else
// Todo
#define OSL_FILE_NAME __FILE__
#endif // __FILE_NAME__

#define OSL_VERBOSE	0
#define OSL_DEBUG	1
#define OSL_INFO	2
#define OSL_WARN	3
#define OSL_ERROR	4
#define OSL_FATAL	5
#define OSL_NO_LOGGING 10

#ifndef OSL_LOG_LEVEL
#define OSL_LOG_LEVEL OSL_VERBOSE
#endif // OSL_LOG_LEVEL

#ifdef __cplusplus
extern "C" {
#endif

void __oslLog(int logLevel, FILE *fileBuffer, int lineNum, const char *filename, const char *format, ...);

#ifdef __cplusplus
}
#endif


#if OSL_LOG_LEVEL <= OSL_VERBOSE
#define oslLogVerbose(...) __oslLog(OSL_VERBOSE, stdout, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogVerbose(...) do {} while (0)
#endif

#if OSL_LOG_LEVEL <= OSL_DEBUG
#define oslLogDebug(...) __oslLog(OSL_DEBUG, stdout, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogDebug(...) do {} while (0)
#endif

#if OSL_LOG_LEVEL <= OSL_INFO
#define oslLogInfo(...) __oslLog(OSL_INFO, stdout, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogInfo(...) do {} while (0)
#endif

#if OSL_LOG_LEVEL <= OSL_WARN
#define oslLogWarn(...) __oslLog(OSL_WARN, stdout, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogWarn(...) do {} while (0)
#endif

#if OSL_LOG_LEVEL <= OSL_ERROR
#define oslLogError(...) __oslLog(OSL_ERROR, stderr, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogError(...) do {} while (0)
#endif

#if OSL_LOG_LEVEL <= OSL_FATAL
#define oslLogFatal(...) __oslLog(OSL_FATAL, stderr, __LINE__, OSL_FILE_NAME, __VA_ARGS__)
#else
#define oslLogFatal(...) do {} while (0)
#endif

#endif // OytovSimpleLogging_h


#if defined(OYTOV_SIMPLE_LOGGING_IMPLEMENTATION)
#include <stdarg.h>
#include <time.h>

#if defined(__WIN32) && defined(OSL_COLORFUL)
#include <stdlib.h>
#endif

void __oslLog(int logLevel, FILE *fileBuffer, int lineNum, const char *filename, const char *format, ...) {
#ifdef OSL_COLORFUL
#ifdef __WIN32
	static int initted = 0;
	if (initted == 0) {
		initted = 1;
		system("");
	}
#endif

	const static char *logLevelLookup[] = {
		"\033[1mVERBOSE\033[22m",
		"\033[36mDEBUG\033[39m",
		"\033[1;32mINFO\033[22;39m",
		"\033[1;33mWARN\033[22;39m",
		"\033[33mERROR\033[39m",
		"\033[31mFATAL\033[39m"
	};
#else
	const static char *logLevelLookup[] = {
		"VERBOSE",
		"DEBUG",
		"INFO",
		"WARN",
		"ERROR",
		"FATAL"
	};
#endif

#if !(defined(OSL_NO_DATE_LOGGING) && defined(OSL_NO_TIME_LOGGING))
	time_t now = time(NULL);
	struct tm tmNow = *localtime(&now);
#endif

#ifndef OSL_NO_DATE_LOGGING
	char dateBuf[14];
	strftime(dateBuf, sizeof(dateBuf), "[%Y-%m-%d]", &tmNow);
	dateBuf[sizeof(dateBuf)-1] = '\0';
#else
	char dateBuf[1] = {'\0'};
#endif

#ifndef OSL_NO_TIME_LOGGING
	char timeBuf[12];
	strftime(timeBuf, sizeof(timeBuf), "[%H:%M:%S]", &tmNow);
	timeBuf[sizeof(timeBuf)-1] = '\0';
#else
	char timeBuf[1] = {'\0'};
#endif

	fprintf(fileBuffer, "%s%s[%s][%s:%d] ", dateBuf, timeBuf, logLevelLookup[logLevel], filename, lineNum);


	// Print the user's message
	va_list vargs;
	va_start(vargs, format);
	vfprintf(fileBuffer, format, vargs);
	va_end(vargs);
}

#endif // OYTOV_SIMPLE_LOGGING_IMPLEMENTATION