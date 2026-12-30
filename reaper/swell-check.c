// loads the built libSwell and resolves what REAPER's desktop plugins call through it
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const char* names[] = {"BrowseFile_SetTemplate", "BrowseForDirectory", "BrowseForFiles", "BrowseForSaveFile",
    "DestroyWindow", "EnableWindow", "EnumWindows", "GetClassName", "GetDlgItemText", "GetForegroundWindow", "GetMenu",
    "GetMenuItemCount", "GetMenuItemInfo", "GetSubMenu", "GetWindow", "GetWindowLong", "GetWindowRect",
    "IsWindowEnabled", "IsWindowVisible", "MessageBox", "PostMessage", "SendMessage", "SetDlgItemText",
    "SWELL_CreateDialog", "SWELL_GetOSWindow", "SWELL_RunMessageLoop"};

typedef void* (*getfunc)(const char*);

// draws one character in a face that lacks it and returns its ink, or -1
static long draw_ink(getfunc lookup, const char* text, unsigned int* pixels, int size)
{
    void* (*mem_context)(void*, int, int) = (void* (*)(void*, int, int))lookup("SWELL_CreateMemContext");
    void (*delete_context)(void*) = (void (*)(void*))lookup("SWELL_DeleteGfxContext");
    void* (*frame)(void*) = (void* (*)(void*))lookup("SWELL_GetCtxFrameBuffer");
    void* (*create_font)(int, int, int, int, int, char, char, char, char, char, char, char, char, const char*) =
        (void* (*)(int, int, int, int, int, char, char, char, char, char, char, char, char, const char*))lookup("CreateFont");
    void* (*select)(void*, void*) = (void* (*)(void*, void*))lookup("SelectObject");
    void (*text_color)(void*, int) = (void (*)(void*, int))lookup("SetTextColor");
    void (*bk_mode)(void*, int) = (void (*)(void*, int))lookup("SetBkMode");
    int (*draw)(void*, const char*, int, int*, int) = (int (*)(void*, const char*, int, int*, int))lookup("SWELL_DrawText");
    if (!mem_context || !delete_context || !frame || !create_font || !select || !text_color || !bk_mode || !draw)
        return -1;
    void* dc = mem_context(NULL, size, size);
    void* font = create_font(-24, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "DejaVu Sans");
    unsigned int* fb = dc ? frame(dc) : NULL;
    if (!fb || !font)
        return -1;
    memset(fb, 0, sizeof *fb * size * size);
    select(dc, font);
    text_color(dc, 0xffffff);
    bk_mode(dc, 1);
    int rect[4] = {0, 0, size, size};
    draw(dc, text, -1, rect, 0x20);
    long ink = 0;
    for (int i = 0; i < size * size; i++)
        ink += (pixels[i] = fb[i]) & 0xff;
    delete_context(dc);
    return ink;
}

// a fullwidth colon must not draw like a character no font has
static int check_fallback(getfunc lookup)
{
    enum { size = 40 };
    static unsigned int colon[size * size], missing[size * size];
    long colon_ink = draw_ink(lookup, "\xef\xbc\x9a", colon, size);
    long missing_ink = draw_ink(lookup, "\xf4\x8f\xbf\xbd", missing, size);
    int same = !memcmp(colon, missing, sizeof colon);
    if (colon_ink <= 0 || missing_ink <= 0 || same)
    {
        printf("[swell-check] result=fail reason=no_glyph_fallback colon_ink=%ld missing_ink=%ld same=%d\n", colon_ink,
            missing_ink, same);
        return 1;
    }
    printf("[swell-check] fallback=pass colon_ink=%ld missing_ink=%ld\n", colon_ink, missing_ink);
    return 0;
}

int main(int argc, char** argv)
{
    void* library = argc > 1 ? dlopen(argv[1], RTLD_NOW | RTLD_LOCAL) : NULL;
    if (!library)
    {
        printf("[swell-check] result=fail reason=load error=%s\n", dlerror());
        return 1;
    }
    void* (*lookup)(const char*) = (void* (*)(const char*))dlsym(library, "SWELLAPI_GetFunc");
    if (!lookup)
    {
        printf("[swell-check] result=fail reason=no_SWELLAPI_GetFunc\n");
        return 1;
    }
    int missing = 0;
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!lookup(names[i]))
        {
            printf("[swell-check] missing=%s\n", names[i]);
            missing++;
        }
    if (missing)
    {
        printf("[swell-check] result=fail reason=missing count=%d\n", missing);
        return 1;
    }
    return check_fallback(lookup) ? 1 : (printf("[swell-check] result=pass names=%zu\n", sizeof names / sizeof *names), 0);
}
