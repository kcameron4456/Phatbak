#include "Create.h"
#include "Opts.h"
#include "Logging.h"
#include "Utils.h"
#include "ThreadPool.h"
using namespace Utils;

#include <string>
#include <vector>
#include <filesystem>
#include <iostream>
#include <algorithm>
using namespace std;
namespace fs = std::filesystem;

Create::Create () {
    Repo = new RepoInfo (O.RepoDirName);

    // archive name defaults to time
    string ArchName = O.ArchDirName;
    if (ArchName == "")
        ArchName = O.StartTimeTxt;
    assert (ArchName != "");

    // see if we want to base the new archive to a previous one
    bool Rebase = O.Rebase || Repo->LatestArchName == "";
    ArchBase = NULL;
    if (Rebase) {
        printf ("Creating new base archive: %s::%s\n", Repo->Name.c_str(), ArchName.c_str());
    } else {
        printf ("Creating archive: %s::%s using base archive: %s::%s\n",
                Repo->Name.c_str(), ArchName.c_str(), Repo->Name.c_str(), Repo->LatestArchName.c_str());

        ArchBase = new ArchiveBase (Repo, Repo->LatestArchName);
    }

    Arch = new ArchiveCreate (Repo, ArchName, ArchBase);
}

Create::~Create () {
    for (auto Itr : Inodes) {
        u32 Dev = Itr.first;
        for (auto Itr : Inodes[Dev]) {
            InodeInfo *Inode    = Itr.second;
            assert (Inode);
            delete Inode;
        }
    }
    delete Arch;
    if (ArchBase)
        delete ArchBase;
    delete Repo;
}

void Create::DoCreate () {
    // find unique roots of file args so we can
    // archive them with proper attributes
    map <string, bool> Roots;
    for (auto &Dir : O.FileArgs) {
        vecstr Parts = CanonizeFileNameToParts (Dir);
        Parts.pop_back(); // remove the user-specified dir/file
        vecstr Root;
        for (auto &Part : Parts) {
            Root.push_back(Part);
            Roots [string ("/") + JoinStrs (Root, "/")] = 1;
        }
    }

    // sort the roots to archive them in top down order
    vecstr Sorted;
    for (auto Itr : Roots)
        Sorted.push_back (Itr.first);
    sort (Sorted.begin(), Sorted.end());

    // archive the root dirs
    for (auto Dir : Sorted)
        DoCreate (Dir, 0);

    // do the user-specified dirs
    for (auto Dir : O.FileArgs)
        DoCreate (CanonizeFileName(Dir));

    // wait for threads to complete
    ThreadPool.WaitIdle();

    Repo->Finish(O.ArchDirName);
}

void Create::DoCreate (const string &Name, bool Recurse) {
    if (O.ShowFiles)
        cout << Name << endl;

    // create local and archive file structures
    LiveFile       *LF   = new LiveFile (Name);
    ArchFileCreate *AF   = new ArchFileCreate (Arch, LF);

    // if the device and inode has already been seen, process hard link
    InodeInfo *INode = NULL;
    if (u32 INodeNum = LF->INode()) {
        u32 Dev = LF->Dev();

        InodesMtx.lock();

        if (Inodes.count (Dev) && Inodes [Dev].count(INodeNum)) {
            // this dev/inode combo has been seen before
            INode = Inodes [Dev][INodeNum];

            InodesMtx.unlock();

            // create the link
            assert (INode);
            function <void()> Task = [=](){AF->CreateLink(INode);};
            ThreadPool.Execute (Task, 0);

            // that's all
            return;
        } else {
            // remember the first instance of this dev/inode combo
            INode = new InodeInfo;
            INode->ListEntry.Name  = Name;
            INode->Complete        = false;
            Inodes [Dev][INodeNum] = INode;
        }

        InodesMtx.unlock();
    }

    // get list of directory children, if they exist
    // NOTE: do this here since AF->Create(Inode) frees the LF
    vecstr Subs = LF->GetSubs();

    // create the archived file
    function <void()> Task = [=](){AF->Create(INode);};
    ThreadPool.Execute (Task, 0);

    // create sub dirs/files
    if (Recurse) {
        // ignore caches if desired
        if (O.ExcludeCaches)
            for (auto Sub : Subs)
                if (IsCacheDirTag (Sub)) {
                    Subs.clear();
                    if (O.KeepExcludeTags)
                        Subs.push_back (Sub);
                    break;
                }

        // archive the children
        for (auto &Sub : Subs) {
            function <void()> Task = [=,this]() {
                DoCreate (Sub);
            };

            // this severely slows everything down
            // consumes too many threads, I guess
            //ThreadPool.Execute (Task);

            // just run it here
            (Task)();
        }
    }
}
