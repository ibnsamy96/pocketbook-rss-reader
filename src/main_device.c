/* Device entry point (placeholder: verifies the toolchain and InkView linking). */
#include <inkview.h>

static int handler(int type, int par1, int par2)
{
    (void)par1;
    (void)par2;
    if (type == EVT_SHOW) {
        ClearScreen();
        ifont *f = OpenFont(DEFAULTFONT, 32, 1);
        SetFont(f, BLACK);
        DrawTextRect(0, ScreenHeight() / 2, ScreenWidth(), 40, "RSS Reader", ALIGN_CENTER);
        FullUpdate();
        CloseFont(f);
    } else if (type == EVT_KEYPRESS || type == EVT_POINTERUP) {
        CloseApp();
    }
    return 0;
}

int main(void)
{
    InkViewMain(handler);
    return 0;
}
