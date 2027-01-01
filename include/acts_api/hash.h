#ifndef __ACTS_API_HASH_H__
#define __ACTS_API_HASH_H__
#include "api.h"
/*
 * Atian Tools Hash API
 */

// hash function names
#define ACTS_API_HASH_XHASH "h64"
#define ACTS_API_HASH_IW9_XHASH_ASSET "res"
#define ACTS_API_HASH_T89_XHASH_SCR "h32"
#define ACTS_API_HASH_IW9_XHASH_SCR "iw9"
#define ACTS_API_HASH_T10_XHASH_SCR "bo6"
#define ACTS_API_HASH_T10_XHASH_SCR_SP "bo6sp"
#define ACTS_API_HASH_T7_XHASH "t7"
#define ACTS_API_HASH_XHASH_32 "tag"
#define ACTS_API_HASH_XHASH_DVAR "dvar"
#define ACTS_API_HASH_XHASH_OMNVAR "omnvar"
#define ACTS_API_HASH_XXH32 "xxh32"
#define ACTS_API_HASH_XXH64 "xxh64"
#define ACTS_API_HASH_XXH64_IV "xxh64iv"

// hash function
typedef uint64_t (*ActsAPIHash_HashFunction)(const char* text);

// Hash type
typedef struct {
    // internal id
    const char* id;
    // hash description
    const char* desc;
    // hash function
    ActsAPIHash_HashFunction hashFunc;
} ActsAPIHash_HashType;

// Hash types list
typedef struct {
    // values
    ActsAPIHash_HashType* values;
    // count
    size_t count;
} ActsAPIHash_HashTypeList;

// Decoded error code (bo4/cw)
typedef const char* ActsAPIHash_ErrorCode[4];

// Hash index
typedef struct {
    size_t structSize;
    // index id
    const char* id;
    // index description
    const char* desc;
    // true if the index isn't part of the "all" download
    bool ignored;
} ActsAPIHash_HashIndex;

// Hash index handler, return false to stop the iteration
typedef bool (*ActsAPIHash_HashIndexHandler)(const ActsAPIHash_HashIndex* index, void* ud);

// ActsAPIHash_DownloadHashIndexes options
typedef struct {
    size_t structSize;
    // index ids (see ActsAPIHash_GetHashIndexes) or urls
    const char** ids;
    // number of ids
    size_t idsCount;
    // remove the previous indexes before downloading
    bool fresh;
    // merge the indexes after the download
    bool merge;
    // compression used for the merge, nullptr for the default one
    const char* compression;
    // progress handler, can be nullptr
    ActsProgressHandler* progress;
} ActsAPIHash_DownloadHashIndexesOption;

/*
 * @return the registered hashes list
 */
ACTS_COMMON_API ActsAPIHash_HashTypeList* ActsAPIHash_GetHashesList();
/*
 * Get a registed hash function
 * @param id hash function id
 * @return the registered hashes list
 */
ACTS_COMMON_API ActsAPIHash_HashFunction ActsAPIHash_GetHashFunction(const char* id);
/*
 * Encode a t89 error code
 * @param code output
 * @param val value to encode
 * @param alternative use alternative names
 */
ACTS_COMMON_API void ActsAPIHash_EncodeErrorCode(ActsAPIHash_ErrorCode* code, uint32_t val, bool alternative);
/*
 * Decode a t89 error code
 * @param code input
 * @return decoded value or 0 if error
 */
ACTS_COMMON_API uint32_t ActsAPIHash_DecodeErrorCode(const ActsAPIHash_ErrorCode* code);
/*
 * Convert error code to string
 * @param code error code
 * @return string
 */
ACTS_COMMON_API const char* ActsAPIHash_ErrorCodeToStr(const ActsAPIHash_ErrorCode* code);
/*
 * Alloc string hash memory, it is used to store the hashes
 * @param len size
 * @return allocated memory
 */
ACTS_COMMON_API void* ActsAPIHash_AllocHashMemory(size_t len);
/*
 * Clone a string
 * @param str
 * @return copy str
 */
ACTS_COMMON_API const char* ActsAPIHash_CloneHashStr(const char* str);
/*
 * Clean the storage
 */
ACTS_COMMON_API void ActsAPIHash_Clean();
/*
 * Add a hash to the store
 * @param value hash value
 * @param str unhashed value
 * @param clone clone the unhashed value
 * @return allocated string or str if clone = false
 */
ACTS_COMMON_API const char* ActsAPIHash_AddPrecomputed(uint64_t value, const char* str, bool ACTS_DEFAULT(clone, true));
/*
 * Extract a string pointer
 * @param hash value to lookup
 * @return unhashed value or nullptr if not in the store
 */
ACTS_COMMON_API const char* ActsAPIHash_ExtractPtr(uint64_t hash);
/*
 * Extract a string representation
 * @param type type of the hash
 * @param hash hash value
 * @param out out buffer
 * @param outSize out buffer size
 * @return if the value was in the store
 */
ACTS_COMMON_API bool ActsAPIHash_Extract(const char* type, uint64_t hash, char* out, size_t outSize);
/*
 * Extract a string representation
 * @param type type of the hash
 * @param hash hash value
 * @return hash representation
 */
ACTS_COMMON_API char* ActsAPIHash_ExtractTmp(const char* type, uint64_t hash);
/*
 * Read the default hash files
 */
ACTS_COMMON_API void ActsAPIHash_ReadDefaultHashFiles();
/*
 * Read the default hash files
 * @param progress progress handler
 */
ACTS_COMMON_API void ActsAPIHash_ReadDefaultHashFilesP(ActsProgressHandler* progress);

/*
 * Iterate over the known hash indexes which can be downloaded
 * @param handler index handler
 * @param ud handler user data
 */
ACTS_COMMON_API void ActsAPIHash_GetHashIndexes(ActsAPIHash_HashIndexHandler handler, void* ud);
/*
 * Download hash indexes
 * @param options download options
 * @return success or failure, ActsGetAPILastMessage is set to the result status
 */
ACTS_COMMON_API ActsStatus ActsAPIHash_DownloadHashIndexes(const ActsAPIHash_DownloadHashIndexesOption* options);

#endif // __ACTS_API_HASH_H__