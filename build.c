#define COB_IMPLEMENTATION
#include "../cob.h"

int main(int argc, char **argv)
{
    COB_GO_REBUILD(argc, argv);

    Cob *f = cob_new(argc, argv);
    
    CobConfig *cfg = cob_configure(f, "g++", NULL);
    if (!cfg) return 1;

    CobFlags *fl = cob_flags_new(f);
    
    cob_flags_add_cflags_from_str(fl, "-std=c++20 -fPIC -D_GNU_SOURCE -D_GLIBCXX_USE_CXX11_ABI=1 -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS");
    cob_flags_add_includes_from_str(fl, "include");
    
    cob_flags_add_ldflags_from_str(fl, "-shared -L/usr/lib -lLLVM-22");

    int c1 = cob_compile(f, "lib/CHA.cpp", "build/lib/CHA.o", fl);
    int c2 = cob_compile(f, "lib/CHAPass.cpp", "build/lib/CHAPass.o", fl);
    
    CobObjs objs = {0};
    const char *obj_paths[] = { "build/lib/CHA.o", "build/lib/CHAPass.o" };
    objs.paths = obj_paths;
    objs.count = 2;
    
    cob_link(f, "build/CHA.so", objs, fl);

    return cob_build(f);
}
