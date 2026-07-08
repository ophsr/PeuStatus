#pragma once

#if defined(PEU_MODE_STANDALONE) && defined(PEU_MODE_MANAGED)
#error "Defina somente um modo de produto"
#endif

#if !defined(PEU_MODE_STANDALONE) && !defined(PEU_MODE_MANAGED)
#define PEU_MODE_STANDALONE
#endif

inline bool isManagedMode()
{
#ifdef PEU_MODE_MANAGED
    return true;
#else
    return false;
#endif
}

inline const char *productModeName()
{
    return isManagedMode() ? "managed" : "standalone";
}

