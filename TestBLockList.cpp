#include "BlockList.h"
#include "Logging.h"
#include "Opts.h"

#include <set>
#include <random>
#include <iterator>
#include <inttypes.h>

BlockList                     List ("Test");
set <i64>                     Allocated, UnAllocated;
default_random_engine         generator (12345);
int                           TestCounter;
int                           ComIdx;
const char*                   ComIdxNames [3] = {"DoAlloc", "DoFree ", "DoMark "};
int                           MaxIdx = 100;

#define MYDBG(...) { if (O.DebugPrint) { \
    char Msg [2000]; \
    snprintf (Msg, 2000, __VA_ARGS__);  \
    DBG ("Count:%d Op:%s >> %s", TestCounter, ComIdxNames[ComIdx], Msg); \
}}

i64 RandomSetSelect (set <i64> &Set) {
    if (!Set.size())
        return -1;
    uniform_int_distribution<int> distribution(0,Set.size()-1);
    int Offset = distribution(generator);
    auto it = Set.begin();
    advance (it, Offset);
    return (*it);
}

void DoAlloc () {
    i64 Idx = List.Alloc();
    MYDBG ("%s: Allocated : %" PRId64 "\n", ComIdxNames[ComIdx], Idx);

    if (Allocated.count(Idx))
        THROW_PBEXCEPTION ("Alloc returned already in Allocated set: %d", Idx);
    Allocated.insert(Idx);

    if (UnAllocated.count(Idx))
        UnAllocated.erase (Idx);
}

void DoFree () {
    i64 ToFree = RandomSetSelect (Allocated);
    if (ToFree < 0)
        return;

    MYDBG ("%s: Freeing   : %" PRId64 "\n", ComIdxNames[ComIdx], ToFree);

    List.Free (ToFree);

    UnAllocated.insert(ToFree);
      Allocated.erase (ToFree);
}

void DoMark () {
    i64 ToMark = RandomSetSelect (UnAllocated);
    if (ToMark < 0)
        return;

    MYDBG ("%s: Marking   : %" PRId64 "\n", ComIdxNames[ComIdx], ToMark);
    List.MarkAllocated (ToMark);

      Allocated.insert(ToMark);
    UnAllocated.erase (ToMark);
}

void StatusCheck () {
    i64 ListSize    = List.CountAllocated();
    i64 AllocSize   = Allocated.size();
    i64 UnAllocSize = UnAllocated.size();
    MYDBG ("ListSize = %d, AllocSize=%d UnAllocSize=%d\n", (int)ListSize, (int)AllocSize, (int)UnAllocSize);
    if (ListSize != AllocSize)
        THROW_PBEXCEPTION ("Allocation counts don't match:  Found:%" PRId64 " Expected:%" PRId64, ListSize, AllocSize);
}

int main (int argc, char **argv) {
    O.BlockNumModulus = 100;
    O.DebugPrint = 0;
    u64 RandSeed = 1234;

    try {
        int TestCount = 1000000;
        for (int i = 1; i < argc; i++) {
            if (string ("-c") == argv[i])
                TestCount = stoi (string (argv[++i]), NULL, 10);
            else if (string ("-m") == argv[i])
                MaxIdx = stoi (string (argv[++i]), NULL, 10);
            else if (string ("-s") == argv[i])
                RandSeed = stoull (string (argv[++i]), NULL, 10);
            else if (string ("-d") == argv[i])
                O.DebugPrint = 1;
            else
                THROW_PBEXCEPTION ("Unrecognized argument: %s", argv[i]);
        }

        MYDBG ("TestCount:%d MaxIdx:%d Seed:%lu\n", TestCount, MaxIdx, RandSeed);

        generator.seed (RandSeed);

        // generate list of unallocated blocks
        for (int i = 0; i <= MaxIdx; i++) {
            UnAllocated.insert(i);
        }

        // main test loop
        // try randomized alloc, free, mark
        uniform_int_distribution<int> distribution(0,2);
        for (TestCounter = 1; TestCounter <= TestCount; TestCounter++) {
            ComIdx = distribution(generator);
            switch (ComIdx) {
                case 0 : DoAlloc(); break;
                case 1 : DoFree (); break;
                case 2 : DoMark (); break;
                default: THROW_PBEXCEPTION ("Bad ComIdx: %d", ComIdx);
            }

            StatusCheck ();
        }
    }

    // handle exceptions
    catch (const char *msg) {
        fprintf (stderr, "Exception: %s\n", msg);
        return 1;
    }
    catch (PB_Exception &PBE) {
        PBE.Handle();
    }
}
