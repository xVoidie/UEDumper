#pragma once

#define RELEASE_1_1_BETA   0
#define RELEASE_1_1_FINAL  1
#define RELEASE_1_2_BETA   2
#define RELEASE_1_2_FINAL  3
#define RELEASE_1_3_BETA   4
#define RELEASE_1_3_FINAL  5
#define RELEASE_1_4_BETA   6
#define RELEASE_1_4_FINAL  7
#define RELEASE_1_5_BETA   8
#define RELEASE_1_5_FINAL  9
#define RELEASE_1_6_BETA   10
#define RELEASE_1_6_FINAL  11
#define RELEASE_1_7_BETA   12
#define RELEASE_1_7_FINAL  13
#define RELEASE_1_8_BETA   14
#define RELEASE_1_8_FINAL  15
#define RELEASE_1_9_BETA   16
#define RELEASE_1_9_FINAL  17
#define RELEASE_1_10_BETA  18
#define RELEASE_1_10_FINAL 19
#define RELEASE_1_11_BETA  20
#define RELEASE_1_11_FINAL 21

#define DUMPER_VERSION RELEASE_1_11_FINAL

#define UE_NOT_SET 99
#define UE_4_19    0
#define UE_4_20    1
#define UE_4_21    2
#define UE_4_22    3
#define UE_4_23    4
#define UE_4_24    5
#define UE_4_25    6
#define UE_4_26    7
#define UE_4_27    8
#define UE_5_00    9
#define UE_5_01    10
#define UE_5_02    11
#define UE_5_03    12
#define UE_5_04    13
#define UE_5_05    14
#define UE_5_06    15
#define UE_5_07    16

#define UE_VERSION UE_4_27

#define WRITE_STATIC_ASSERT_TESTS 1

#define USE_FNAME_ENCRYPTION      0
#define WITH_CASE_PRESERVING_NAME 0
#define BREAK_IF_INVALID_NAME     1

#if UE_VERSION < UE_4_23
#define GNAMES_POOL_OFFSET 0
#endif

#if UE_VERSION > UE_5_00
#define UE_FNAME_OUTLINE_NUMBER 0
#endif

#if UE_VERSION == UE_4_25
#define USE_LOWERCASE_STRUCT 0
#endif

#if UE_VERSION >= UE_4_25
#define STATS 0

#if !STATS
#define FUOBJECTITEM_SIZE 24
#else
#define FUOBJECTITEM_SIZE 32
#endif
#else
#define FUOBJECTITEM_SIZE 24
#endif

#define UE_BLUEPRINT_EVENTGRAPH_FASTCALLS 1

#if UE_VERSION >= UE_5_00
#define WITH_LIVE_CODING 0
#endif

#if UE_VERSION >= UE_4_22
#define USTRUCT_FAST_ISCHILDOF_IMPL 1
#endif

#if UE_VERSION >= UE_4_25
#define WITH_EDITORONLY_DATA 0
#endif

#define GOBJECTS_XOR_ECRYPTION_KEY    0x0
#define CHUNK_PADDING                 0x0
#define FUOBJECTITEM_OBJECTPTR_OFFSET 0x0
