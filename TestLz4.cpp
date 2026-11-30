#include <string>
#include <stdlib.h>
#include <stdio.h>
#include <lz4frame.h>

using namespace std;

int main () {
    string InStr (2000, 'A');
    printf ("Input (%d bytes) = %s\n", (int)InStr.size(), InStr.c_str());

    LZ4F_frameInfo_t LZ4_FrameInfo    = LZ4F_INIT_FRAMEINFO;
    LZ4_FrameInfo.blockSizeID         = LZ4F_max1MB;
    LZ4_FrameInfo.blockMode           = LZ4F_blockIndependent;
    LZ4_FrameInfo.contentChecksumFlag = LZ4F_noContentChecksum;
    LZ4_FrameInfo.blockChecksumFlag   = LZ4F_blockChecksumEnabled;

    LZ4F_preferences_t LZ4_Preferences = LZ4F_INIT_PREFERENCES;
    LZ4_Preferences.frameInfo          = LZ4_FrameInfo;
    LZ4_Preferences.compressionLevel   = 1;

    //// Compress
    int OutBufSize = LZ4F_compressFrameBound(InStr.size(), &LZ4_Preferences);
    string CompStr (OutBufSize+1, 'X');
    int CompSize = LZ4F_compressFrame (CompStr.data(), OutBufSize, InStr.data(), InStr.size(), &LZ4_Preferences);
    if (CompSize < 1 || CompSize > OutBufSize) {
        printf ("LZ4 Compress error: %d\n", CompSize);
        exit(1);
    }
    CompStr[CompSize] = '\0';
    printf ("Compressed size (%d bytes)\n", CompSize);
    printf ("lz4 header size = %d\n", (int)LZ4F_headerSize (CompStr.data(), CompStr.size()));

    //// Decompress
    LZ4F_dctx *LZ4;
    auto LZ4F_Code = LZ4F_createDecompressionContext (&LZ4, LZ4F_VERSION);
    if (LZ4F_isError (LZ4F_Code)) {
        printf ("Can't create lz4 decompression context: %s\n", LZ4F_getErrorName(LZ4F_Code));
        exit (1);
    }
    const LZ4F_decompressOptions_t LZ4_DecompOpts = {0,0,0,0};

    // loop until decompression is complete
    char OutBuf [1000000];
    int    AllocAmt   = 200;
    int    TotalIn    = 0;
    int    TotalOut   = 0;
    int    TotalAlloc = 0;
    do {
        TotalAlloc     += AllocAmt;
        size_t InBytes  = CompSize   - TotalIn;
        size_t OutBytes = TotalAlloc - TotalOut;

        LZ4F_Code = LZ4F_decompress (LZ4, OutBuf+TotalOut, &OutBytes, CompStr.data()+TotalIn, &InBytes, &LZ4_DecompOpts);
        if (LZ4F_isError (LZ4F_Code)) {
            printf ("Decompression Error: %s\n", LZ4F_getErrorName(LZ4F_Code));
            exit (1);
        }

        TotalIn  += InBytes;
        TotalOut += OutBytes;

        printf ("InBytes:%d TotalIn:%d OutBytes:%d TotalOut:%d\n", (int)InBytes, TotalIn, (int)OutBytes, TotalOut);
    } while (LZ4F_Code);
    OutBuf[TotalOut] = '\0';
    printf ("Decompressed (%d bytes) = %s\n", TotalOut, OutBuf);

    LZ4F_Code = LZ4F_freeDecompressionContext (LZ4);
    if (LZ4F_isError (LZ4F_Code)) {
        printf ("Can't free lz4 decompression context: %s\n", LZ4F_getErrorName(LZ4F_Code));
        exit (1);
    }

    return 0;
}
