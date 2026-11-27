DEFTARGS = PhatBak

MYCFLAGS  = -Wall -Werror -Wno-error=parentheses
#MYCFLAGS += -rdynamic
DBGMSG = -DDBGMSG
ifdef DBG
    # DBG=1 creates debuggable code else fastest
    MYCFLAGS  += -g -O0 -fweb $(DBGMSG) -DLOCKCHECK -D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC
else
    MYCFLAGS  += -O3 -funroll-loops -finline-functions -fno-diagnostics-color -DNDEBUG
endif

CXXFLAGS =
CPPVERSION = -std=c++23
CPPFLAGS += $(CPPVERSION) $(MYCFLAGS)
LDFLAGS  += $(CPPVERSION) -lpthread -lstdc++fs -lmhash
LDFLAGS  += -lzstd -llz4
LDFLAGS  += -lstdc++exp # needed for now for c++23 stdlib stacktrace
LDFLAGS  += -rdynamic
LDFLAGS  += -lacl
LDFLAGS  += -lstdc++fs

ifneq ($(CLANG),)
    CC  = clang -Wno-ignored-optimization-argument
    CXX = clang -Wno-ignored-optimization-argument
    LD  = clang
endif

ifdef PROF
    LDFLAGS += -lprofiler
endif

.PHONY: default
default:  $(DEFTARGS)

# git tags dependency doesn't work
# you need to force a rebuild (e.g. make clean) to extract new version tag
Version.h: MakeVersionHdr .git/refs/tags
	MakeVersionHdr $@

Opts.o: Version.h

# needed for gnu make build but breaks makepp
#PhatBak: Archive.o BlockList.o BusyLock.o Comp.o Create.o Extract.o Hash.o LiveFile.o Logging.o Opts.o RepoInfo.o ThreadPool.o Utils.o

.PHONY: clean
clean:
	rm -f *.o
	rm -f Version.h
	rm -rf .makepp
	rm -f PhatBak UtilsTest
