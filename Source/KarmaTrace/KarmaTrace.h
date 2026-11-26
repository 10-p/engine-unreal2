/*=============================================================================
	KarmaTrace.h: the trace of the calls the engine and Golem make into
	Karma (KarmaTrace.cpp), for comparing the stock DLLs with the native
	build call by call (tools/test/karma-trace).
=============================================================================*/

#ifndef _INC_KARMATRACE
#define _INC_KARMATRACE

#ifdef __cplusplus
extern "C" {
#endif

// Starts the trace into File (a line per call); Tick is the test run's tick counter, logged with every call.
// The stock build detours the boundary functions in Engine.dll and GlmLib.dll here (call it after they are
// loaded and before Karma starts); the native build (U2_KARMA_TRACE) has them wrapped at link time.
// Returns the number of functions or sites traced, 0 when the file could not be opened.
int KarmaTraceInit( const char* File, const int* Tick );

#ifdef __cplusplus
}
#endif

#endif
