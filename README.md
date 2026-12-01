PhatBak is a file backup utility for Linux and similar operating systems.  
  
Features:  
    Easy to use  
    Automatic incremental backups  
    Uses hard links to reduce redundant data storage  
    Written in compiled language (C++)  
    Multi-threaded  
    Archive format in human-readable form  
    Usage and command line are similar to borg backup  
  
  
```
man(1)                                                                   PhatBak man page                                                                  man(1)

NAME
       Phatbak - Multithreaded file Backup/Restore utility

SYNOPSIS
       PhatBak init              <Repo>
       PhatBak create  [options] <Repo>[::Archive] [file/directory arguments]
       PhatBak extract [options] <Repo>[::Archive] [file/directory arguments]
       PhatBak test    [options] <Repo>[::Archive]
       PhatBak compare           <Repo>[::Archive] [file/directory arguments]
       PhatBak list              <Repo>[::Archive]
       PhatBak latest            <Repo>

DESCRIPTION
       PhatBak  is  a  backup/restore utility designed to be fast, easy to use and space efficient.  All directories, files, symbolic links, fifos, and pipes are
       backed up and restored.  Permissions, ACLs, and modification times are retored as well.  Hard-link state is restored to the greatest degree possible  (as‐
       suming all links to a file are backed up).

       A  PhatBak repository (repo) is essentially just a directory.  The repo directory contains one or more archive directories.  An archive directory contains
       three main elements:
            List:
                 A file containing the names of all archived files and directories (hereafter just called "files") along  with  attibutes  such  as  permissions,
                 ACLs, and modification time.
            Chunks:
                 A  directory containing chunks (portions) of data for regular files.  For performance, PhatBak avoids putting too many files within a single di‐
                 rectory by splitting chunk indexes into a tree of directories of limited size (see --BlockNumModulus).
            FInfo:
                 A directory containing files which point to chunks.  The directory structure is the same as the Chunks dir.

       When creating the second and subsequent archives in a repo, PhatBak will (by default) use the most recent archive as a "base".  When using a base archive,
       PhatBak just creates hard links to the base archive for any regular file whose size and modification time matches the base.  Otherwise, PhatBak will  com‐
       pare each chunk to the base archive and create hard links for each unchanged chunk and new chunk files for those that don't match.

OPERATIONS
       init
            Intialize a directory for use as a PhatBak repository.  If the directory doesn't exist, it will be created.
       create
            Create a backup archive from a list of files and directories to be backup up.  If the archive name isn't given, PhatBak with create an archive of the
            form "YYYYMMDD_HHMMSS" based on the current time.  If no file arguments are given the current working directory will be archived.
       extract
            Extract archived files.  The files are placed into a new directory "PhatBackExtract" in the current working directory.  if "file/directory arguments"
            are given, extract only those files.  If no archive is specified, use the most recent archive as describe for "create."
       test
            Test the integrity of an archive.
       compare
            Compare an archive against existing files.  Limit to comparing file arguments, if given.
       list
            If only a repo is specified, list all archives.  If an archive is specified, list archived files.
       latest
            Print the name of the latest archive (of form YYYY_MM_DD_HHMM_SS) to stdout.
       version
            Display PhatBak version info and exit.

OPTIONS
       -v
            Display files while creating or extracting an archive.
       -T num
            Specify the number of helper threads to spawn.  Defaults to 100. Use 0 for single-threaded mode.
       --Rebase
            For create operation, force a new base archive (instead of using existing archive as the base).
       --BaseArchive <base>
            For create operation, use the specified base archive instead of the automatically selected latest archive.
       --CompType <type>
            Type of compression to use. One of "none, zstd, lz4".  Defaults to "zstd".  Use "none" for uncompressed archive.
       --CompLevel <level>
            Amount of compression effort to use.  Defaults to "2".
            For zstd, valid efforts are 1 to 22. Higher numbers give better compression but slower speed.
            For lz4,  valid efforts are 1 to 12. Higher numbers give faster speed but worse compression.
       --HashType <type>
            Type of hash to use.  Supported hashes are "MD5", "CRC32", "SHA1", "SHA256", and "SHA512".  Defaults to "MD5".
       --ChunkSize <size>
            Size of file fragments (before compression) saved to the archive.  Defaults to "262144".
       --ExtractTarget <target>
            Directory to be created for extracted files.  Default is "./PhatBakExtract_YYYYMMDD_HHMMSS".
       --BlockNumModulus <modulus>
            Integer  used  to  divide  data  blocks  into directories and file names.  Determines tha maximum number of files or directories within each level of
            archive "FInfo" and "Chunks" dirs.  Default is "100".
       --exclude-caches
            Causes PhatBak to exclude contents of directories in which a properly formatted CACHEDIR.TAG file exists.
       --keep-exclude-tags
            When --exclude-caches is given, backup only CACHEDIR.TAG in cache directories.
       --ForceRead
            During create op, forces files to be read from disk even if the modification time matches the base archive.
       -h
       -help
       --help
            Show usage info and exit.
       -version
       --version
            Show version and exit.

RETURN VALUE
       PhatBak returns 0 on success, 1 if any error was detected.

SEE ALSO
       tar(1), borg(1)

BUGS
       No known bugs.

AUTHOR
       Kevin Cameron (phatbak@cameronfamily.org)

v0.7.2                                                                      2026/11/30                                                                     man(1)
```
