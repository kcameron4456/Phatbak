#include "Comp.h"
#include "Opts.h"
#include "Logging.h"

#include <stdlib.h>
#include <zstd.h>
#include <lz4frame.h>

eCompType Comp::CompNameToEnum (const string &Name) {
    for (int i = 0; i < CompType_NULL; i++) {
        if (Name == CompNames [i])
            return (eCompType) i;
    }
    THROW_PBEXCEPTION_FMT ("Unrecognized Compression Algorithm: " + Name);
}

eCompType Comp::CompFlag2CompType (char Flag) {
    return CompFlag2CompType (Flag, O);
}

eCompType Comp::CompFlag2CompType (char Flag, Opts &O) {
    switch (Flag) {
        case 'U' : return CompType_NONE;
        case 'C' : return O.CompType;
        default:
            THROW_PBEXCEPTION_FMT ("Unrecognized compression flag: %c", Flag);
    }
    return O.CompType;
}

char Comp::CompType2CompFlag (eCompType Type) {
    if (Type == CompType_NONE)
        return CompFlagUnComp;
    else
        return CompFlagComp;;
}

void Comp::Compress (const string &InStr, string &OutStr) {
    Compress (O.CompType, InStr, OutStr);
}

void Comp::Compress (eCompType CompType, const string &InStr, string &OutStr) {
    switch (CompType) {
        case Comptype_ZSTD :
            Compress_ZSTD (InStr, OutStr);
            return;
        case Comptype_LZ4 :
            Compress_LZ4 (InStr, OutStr);
            return;
        default:
            THROW_PBEXCEPTION ("Illegal compression type: %d", O.CompType);
    }
}

void Comp::DeCompress (char CompFlag, const string &InStr, string &OutStr) {
    DeCompress (CompFlag2CompType (CompFlag, O), InStr, OutStr);
}

void Comp::DeCompress (eCompType CompType, const string &InStr, string &OutStr) {
    switch (O.CompType) {
        case Comptype_ZSTD :
            DeCompress_ZSTD (InStr, OutStr);
            break;
        case Comptype_LZ4 :
            DeCompress_LZ4 (InStr, OutStr);
            break;
        default:
            THROW_PBEXCEPTION ("Illegal compression type: %d", O.CompType);
    }
}

void Comp::Compress_ZSTD (const string &InStr, string &OutStr) {
    OutStr.resize(ZSTD_COMPRESSBOUND(InStr.size()));
    auto CompSize = ZSTD_compress (OutStr.data(), OutStr.size(), InStr.data(), InStr.size(), O.CompLevel);
    if (ZSTD_isError(CompSize))
        THROW_PBEXCEPTION ("ZSTD Compress error: %s", ZSTD_getErrorName (CompSize));
    OutStr.resize (CompSize);
}

void Comp::DeCompress_ZSTD (const string &InStr, string &OutStr) {
    ZSTD_DStream* ZSTD = ZSTD_createDStream();
    ZSTD_initDStream(ZSTD);

    unsigned AllocAmt   = O.ChunkSize;
    unsigned TotalAlloc = AllocAmt;
    unsigned TotalOut   = 0;

    ZSTD_inBuffer  in_buf = {InStr.data(), InStr.size(), 0};
    ZSTD_outBuffer out_buf;

    // loop until decompression is complete
    do {
        // extract one chunk of decompressed data
        OutStr.resize(TotalAlloc);
        out_buf = {OutStr.data(), TotalAlloc, TotalOut};
        int RVal = ZSTD_decompressStream(ZSTD, &out_buf, &in_buf);
        if (ZSTD_isError(RVal))
            THROW_PBEXCEPTION ("ZSTD Decompress error: %s", ZSTD_getErrorName (RVal));

        TotalOut     = out_buf.pos;
        TotalAlloc  += AllocAmt;
    } while (in_buf.pos < in_buf.size || out_buf.pos >= out_buf.size);

    OutStr.resize(TotalOut);

    ZSTD_freeDStream (ZSTD);
}

void Comp::Compress_LZ4 (const string &InStr, string &OutStr) {
    // set up frame
    LZ4F_frameInfo_t LZ4_FrameInfo    = LZ4F_INIT_FRAMEINFO;
    LZ4_FrameInfo.blockSizeID         = LZ4F_max1MB;
    LZ4_FrameInfo.blockMode           = LZ4F_blockLinked;
    LZ4_FrameInfo.contentChecksumFlag = LZ4F_noContentChecksum;
    LZ4_FrameInfo.blockChecksumFlag   = LZ4F_blockChecksumEnabled;

    LZ4F_preferences_t LZ4_Preferences = LZ4F_INIT_PREFERENCES;
    LZ4_Preferences.frameInfo          = LZ4_FrameInfo;
    LZ4_Preferences.compressionLevel   = O.CompLevel;

    //// Resize output buffer to fit max size of compressor output
    int OutBufSize = LZ4F_compressFrameBound(InStr.size(), &LZ4_Preferences);
    OutStr.resize (OutBufSize);

    //// Compress
    int CompSize = LZ4F_compressFrame (OutStr.data(), OutBufSize, InStr.data(), InStr.size(), &LZ4_Preferences);
    if (LZ4F_isError (CompSize))
        THROW_PBEXCEPTION ("lz4 compression error: %s", LZ4F_getErrorName(CompSize));
    OutStr.resize (CompSize);
}

void Comp::DeCompress_LZ4 (const string &InStr, string &OutStr) {
    LZ4F_dctx *LZ4;
    auto LZ4F_Code = LZ4F_createDecompressionContext (&LZ4, LZ4F_VERSION);
    if (LZ4F_isError (LZ4F_Code)) {
        THROW_PBEXCEPTION ("Can't create lz4 decompression context: %s", LZ4F_getErrorName(LZ4F_Code));
        exit (1);
    }
    const LZ4F_decompressOptions_t LZ4_DecompOpts = {0,0,0,0};

    // loop until decompression is complete
    int    AllocAmt   = O.ChunkSize;
    int    TotalIn    = 0;
    int    TotalOut   = 0;
    int    TotalAlloc = 0;
    do {
        TotalAlloc     += AllocAmt;
        OutStr.resize (TotalAlloc);

        size_t InBytes  = InStr.size() - TotalIn;
        size_t OutBytes = TotalAlloc   - TotalOut;

        LZ4F_Code = LZ4F_decompress (LZ4, OutStr.data()+TotalOut, &OutBytes, InStr.data()+TotalIn, &InBytes, &LZ4_DecompOpts);
        if (LZ4F_isError (LZ4F_Code))
            THROW_PBEXCEPTION ("Decompression Error: %s", LZ4F_getErrorName(LZ4F_Code));

        TotalIn  += InBytes;
        TotalOut += OutBytes;
    } while (LZ4F_Code);
    OutStr.resize (TotalOut);

    LZ4F_Code = LZ4F_freeDecompressionContext (LZ4);
    if (LZ4F_isError (LZ4F_Code))
        THROW_PBEXCEPTION ("Can't free lz4 decompression context: %s", LZ4F_getErrorName(LZ4F_Code));
}

