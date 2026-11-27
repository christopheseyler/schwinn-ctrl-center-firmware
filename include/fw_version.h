// Version du firmware : injectée par tools/version.py (variable FW_VERSION ou
// `git describe --tags`), sinon version de développement.
#pragma once

#ifndef FW_VERSION
#define FW_VERSION "0.0.0-dev"
#endif

#ifndef FW_BUILD_DATE
#define FW_BUILD_DATE __DATE__ " " __TIME__
#endif
