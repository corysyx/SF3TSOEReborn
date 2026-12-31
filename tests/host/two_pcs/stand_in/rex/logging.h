#pragma once
// Everything the hooks log goes nowhere, but is still compiled.
template <class... A> void NoLog(const A&...) {}
#define REXLOG_INFO(...) NoLog(__VA_ARGS__)
#define REXLOG_WARN(...) NoLog(__VA_ARGS__)
#define REXLOG_ERROR(...) NoLog(__VA_ARGS__)
#define REXLOG_DEBUG(...) NoLog(__VA_ARGS__)
