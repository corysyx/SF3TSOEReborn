#pragma once
template <class... A> void NoLog(const A&...) {}
#define REXLOG_INFO(...) NoLog(__VA_ARGS__)
#define REXLOG_WARN(...) NoLog(__VA_ARGS__)
