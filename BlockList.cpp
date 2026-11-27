#include "BlockList.h"
#include "Logging.h"
#include "Utils.h"
#include "ThreadPool.h"

#include <filesystem>
#include <string>
#include <sstream>
#include <inttypes.h>
#include <stdio.h>
namespace fs = std::filesystem;

BlockList::BlockList (const string &topdir) {
    TopDir = topdir;
}

BlockList::~BlockList () {
}

// allocate a block index
// always allocate the lowest available index
i64 BlockList::Alloc () {
    unique_lock<recursive_mutex> lock(Mtx);

    i64 BlkIdx;
    if (Ranges.size() == 0 || Ranges [0].min != 0) {
        // create at head of list if idx 0 isn't allocated
        // create first allocated range
        Ranges.insert (Ranges.begin(), BlockRangeTuple (0,0));
        BlkIdx = 0;
        DBG ("BlockList::Alloc BlkIdx=0\n");
    } else {
        // extent first range (thereby allocating a new block from the new max index)
        BlkIdx = ++Ranges[0].max;
    }

    // see if we need to merge with the next range
    if (Ranges.size() > 1) {
        BlockRangeTuple &Range    = Ranges[0];
        BlockRangeTuple &RangeNxt = Ranges[1];
        if (BlkIdx >= RangeNxt.min)
            THROW_PBEXCEPTION ("Block Allocation list corrupted. BlkIdx:%" PRId64 " NextMin:%" PRId64, BlkIdx, RangeNxt.min);
        if (BlkIdx == RangeNxt.min-1) {
            // merge ranges 0 and 1
            Range.max = RangeNxt.max;
            Ranges.erase (Ranges.begin()+1);
        }
    }

    DBG ("BlockList::Alloc BlkIdx=%ld\n", BlkIdx);
    return BlkIdx;
}

// free a block index from the allocated blocks
void BlockList::Free (i64 BlkIdx) {
    unique_lock<recursive_mutex> lock(Mtx);
    assert (BlkIdx >= 0);

    // find the range containing the block index
    i64 RangeIdx = FindRange (BlkIdx);
    if (RangeIdx < 0)
        THROW_PBEXCEPTION ("BlockList::Free (%s) Attempt to free unallocated index: %" PRId64, TopDir.c_str(), BlkIdx);
    BlockRangeTuple &Range = Ranges[RangeIdx];
    assert (BlkIdx >= Range.min && BlkIdx <= Range.max);

    if (Range.min == BlkIdx) {
        // free from low end of range
        Range.min++;
    } else if (Range.max == BlkIdx) {
        // free from high end of range
        Range.max--;
    } else {
        // free from inside range

        // split the range into two ranges
        BlockRangeTuple RNext (BlkIdx+1, Range.max);
        Ranges.insert (Ranges.begin()+RangeIdx+1, RNext);

        // insert may have broken the previous Range reference
        Range = Ranges[RangeIdx];

        // remove the Block from the range
        Range.max = BlkIdx-1;
    }

    // delete the range if its empty
    if (Range.min > Range.max)
        Ranges.erase(Ranges.begin()+RangeIdx);
}

bool BlockList::IsAllocated (i64 BlkIdx) {
    unique_lock<recursive_mutex> lock(Mtx);
    assert (BlkIdx >= 0);

    // find the range containing the block index
    i64 RangeIdx = FindRange (BlkIdx);
    if (RangeIdx < 0)
        return false;

    BlockRangeTuple Range = Ranges[RangeIdx];
    assert (Range.min <= Range.max);
    assert (Range.min <= BlkIdx);
    return Range.max >= BlkIdx;
}

// mark a block as allocated
void BlockList::MarkAllocated (i64 BlkIdx) {
    unique_lock<recursive_mutex> lock(Mtx);
    assert (BlkIdx >= 0);

    i64 RangeIdx = FindRange (BlkIdx);

    BlockRangeTuple Range;
    if (RangeIdx < 0) {
        // create new first range
        Range = {BlkIdx, BlkIdx};
        RangeIdx = 0;
        Ranges.insert (Ranges.begin(), 1, Range);
    } else {
        Range = Ranges [RangeIdx];
        if (Range.max >= BlkIdx)
            THROW_PBEXCEPTION ("BlockList::MarkAllocated: Attempt to reallocate index: %" PRId64, BlkIdx);

        if (BlkIdx == Range.max+1) {
            // merge with previous range
            Range.max = BlkIdx;
        } else {
            // create a new range
            RangeIdx ++;

            Range = {BlkIdx, BlkIdx};
            Ranges.insert (Ranges.begin() + RangeIdx, 1, Range);
        }
    }

    // merge the range with the next, if needed
    i64 RangeIdxNxt = RangeIdx + 1;
    if ((size_t)RangeIdxNxt < Ranges.size()) {
        BlockRangeTuple NxtRange = Ranges [RangeIdxNxt];
        assert (NxtRange.min > Range.max);

        if (NxtRange.min == Range.max + 1) {
            Range.max = NxtRange.max;
            Ranges.erase (Ranges.begin()+RangeIdxNxt);
        }
    }

    Ranges[RangeIdx] = Range;
}

// find the last tuple which contains or preceeds the given block index
i64 BlockList::FindRange (i64 BlkIdx) const {
    assert (BlkIdx >= 0);
    auto RIdx = FindRange (BlkIdx, 0, Ranges.size()-1);
    assert (RIdx < 0 ||
            ( RIdx < (i64)Ranges.size()   && BlkIdx >= Ranges[RIdx]  .min &&
             (RIdx > (i64)Ranges.size()-2 || BlkIdx  < Ranges[RIdx+1].min)
            )
           );
    return RIdx;
}

// find the last tuple which contains or preceeds the given block index
// (whithin a given extent of range indices)
i64 BlockList::FindRange (i64 BlkIdx, i64 Start, i64 End) const {
    assert (Start >= 0);
    assert (End < (i64)Ranges.size());

    // make it a bit easier for the caller
    if (Start > End)
        return -1;

    // if the index in not in the Start range or any of those following, the search fails
    auto &StartRange = Ranges[Start];
    if (BlkIdx < StartRange.min)
        return -1;

    // if the index is in the End range or one of the following ranges the search is done
    auto &EndRange = Ranges [End];
    if (BlkIdx >= EndRange.min)
        return End;

    // Don't need the already-tested End range now
    End--;
    if (Start > End)
        return -1;

    // do a binary search around the mid point
    i64 MidIdx = (Start + End) / 2;

    i64 HiRidx = FindRange (BlkIdx, MidIdx, End);
    if (HiRidx >= 0)
        return HiRidx;

    i64 LoRidx = FindRange (BlkIdx, Start, MidIdx-1);
    return LoRidx;
}

i64 BlockList::CountAllocated () const {
    i64 Total = 0;
    for (unsigned i = 0; i < Ranges.size(); i++) {
        auto &Range    = Ranges [i];
        assert (Range.max >= Range.min);
        assert (i == Ranges.size()-1 || Range.max < Ranges[i+1].min-1);
        Total += Range.max - Range.min + 1;
    }
    return Total;
}

// convert a block number to a list of directory components
vecstr BlockList::GetSubDirs (i64 BlkIdx) const {
    assert (BlkIdx >= 0);
    vecstr SubDirs;
    i64 TmpIdx = BlkIdx / O.BlockNumModulus;
    while (TmpIdx) {
        unsigned Part   = TmpIdx % O.BlockNumModulus;
                 TmpIdx = TmpIdx / O.BlockNumModulus;

        SubDirs.push_back (string ("d") + to_string (Part));
    }
DBG ("BlockList::GetSubDirs TopDir=%s BlkIdx=%ld SubDirs=%s\n", TopDir.c_str(), BlkIdx, Utils::JoinStrs(SubDirs, " ").c_str());
    return SubDirs;
}

// convert an index into a string containing only subdirs
string BlockList::Idx2SubDirString (i64 BlkIdx) const {
    vecstr SubDirs = GetSubDirs (BlkIdx);
    return Utils::JoinStrs (SubDirs, "/");
}

// convert a block number to a directory path
string BlockList::Idx2DirString (i64 BlkIdx) const {
    return Idx2DirString (BlkIdx, TopDir);
}

string BlockList::Idx2DirString (i64 BlkIdx, const string &Top) const {
    return Top + "/" + Idx2SubDirString (BlkIdx);
}

// convert a block number to a path relative to the top dir
string BlockList::Idx2FileName (i64 BlkIdx) const {
    string Name = Idx2DirString (BlkIdx) + "/" + to_string (BlkIdx);
DBG ("BlockList::Idx2FileName TopDir=%s BlkIdx=%ld Name=%s\n", TopDir.c_str(), BlkIdx, Name.c_str());
    return Name;
}

void BlockList::SlurpBlock (i64 BlkIdx, string &BufStr) const {
    assert (BlkIdx >= 0);
    FILE *F = Utils::OpenReadBin (Idx2FileName (BlkIdx));

    unsigned TotalSize = 0;

    i64 BytesRead;
    do {
        BufStr.resize (TotalSize + O.ChunkSize);
        BytesRead = Utils::ReadBinary (F, BufStr.data() + TotalSize, O.ChunkSize);
        TotalSize += BytesRead;
    } while (BytesRead);

    BufStr.resize (TotalSize);

    fclose (F);
}

void BlockList::SpitBlock (i64 BlkIdx, const string &BufStr) {
    assert (BlkIdx >= 0);
    // create subdirs
    string SubDirName = Idx2DirString(BlkIdx);
    Utils::CreateDir (SubDirName, true);

    FILE *F = Utils::OpenWriteBin (SubDirName + "/" + to_string (BlkIdx));
    Utils::WriteBinary (F, BufStr);
    fclose (F);
}

i64 BlockList::SpitNewBlock (const string &BufStr) {
    i64 Blk = Alloc();
    SpitBlock (Blk, BufStr);
    return Blk;
}

void BlockList::Link (i64 BlkIdx, const string &TargTop) {
    assert (BlkIdx >= 0);
    string DirStr  = Idx2SubDirString (BlkIdx);
    string IdxStr  = to_string        (BlkIdx);

    string Dir     = TopDir + "/" + DirStr;
    Utils::CreateDir (Dir, 1);

    string LinkName = Dir                    + "/" + IdxStr;
    string Target   = TargTop + "/" + DirStr + "/" + IdxStr;
    Utils::Link (LinkName, Target);
}

void BlockList::ReverseAlloc () {
    ReverseAlloc (TopDir);
}

void BlockList::ReverseAlloc (const string &Dir) {
    vecstr SubDirs, SubFiles;
    Utils::SlurpDir (Dir, SubDirs, SubFiles);

    for (auto SubDir : SubDirs) {
        function <void()> Task = [=,this](){ReverseAlloc (Dir + "/" + SubDir);};
        ThreadPool.Execute (Task, 0);
    }

    for (auto SubFile : SubFiles) {
        function <void()> Task = [=,this](){MarkAllocated (strtoull (SubFile.c_str(), NULL, 10));};
        ThreadPool.Execute (Task, 0);
    }
}
