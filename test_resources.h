#include <windows.h>
#include <assert.h>
#include <stdio.h>
enum Kind { OBJ, ICONS, DC, VIEW, FILEMAP, N };
static unsigned take[N], drop[N];
static void *taken(void *ptr, int k) {
    if (ptr) take[k]++;
    return ptr;
}
static BOOL released(BOOL ok, int k) {
    assert(ok);
    drop[k]++;
    assert(drop[k] <= take[k]);
    return ok;
}
static void report(void) {
    const char *names[] = {"font/bitmap","icon","DC","view","mapping handle"};
    for(int i=0;i<N;++i){
        printf("%s created %u released %u\n",names[i],take[i],drop[i]);
        assert(take[i] && take[i]==drop[i]);
    }
}
#define CreateFontW(...) taken(CreateFontW(__VA_ARGS__), OBJ)
#define CreateCompatibleBitmap(...) taken(CreateCompatibleBitmap(__VA_ARGS__),OBJ)
#define DeleteObject(...) released(DeleteObject(__VA_ARGS__),OBJ)
#define CreateCompatibleDC(...) taken(CreateCompatibleDC(__VA_ARGS__),DC)
#define DeleteDC(...) released(DeleteDC(__VA_ARGS__),DC)
#define LoadImageW(...) taken(LoadImageW(__VA_ARGS__),ICONS)
#define DestroyIcon(...) released(DestroyIcon(__VA_ARGS__),ICONS)
#define MapViewOfFile(...) taken(MapViewOfFile(__VA_ARGS__),VIEW)
#define UnmapViewOfFile(...) released(UnmapViewOfFile(__VA_ARGS__),VIEW)
#define OpenFileMappingW(...) taken(OpenFileMappingW(__VA_ARGS__),FILEMAP)
#define CreateFileMappingW(...) taken(CreateFileMappingW(__VA_ARGS__),FILEMAP)
#define CloseHandle(...) released(CloseHandle(__VA_ARGS__),FILEMAP)
