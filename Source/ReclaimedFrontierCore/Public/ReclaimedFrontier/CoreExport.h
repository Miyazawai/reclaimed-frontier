#pragma once

#if defined(_WIN32)
#  ifndef DLLEXPORT
#    define DLLEXPORT __declspec(dllexport)
#  endif
#  ifndef DLLIMPORT
#    define DLLIMPORT __declspec(dllimport)
#  endif
#else
#  ifndef DLLEXPORT
#    define DLLEXPORT
#  endif
#  ifndef DLLIMPORT
#    define DLLIMPORT
#  endif
#endif

#ifndef RECLAIMEDFRONTIERCORE_API
#  define RECLAIMEDFRONTIERCORE_API
#endif
