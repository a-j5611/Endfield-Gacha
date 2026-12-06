/*
终末地抽卡模拟器 图形界面版（重写版，适配新内核）
制作者：爱写作业的好汉（https://space.bilibili.com/3546375050496178）
说明：复用 EndfieldGacha.cpp 的内核（数据读取、DoPulls 抽卡、资源与历史），在其上实现 Win32 界面。
编译：g++ -O2 -std=gnu++17 -finput-charset=UTF-8 -mwindows -o EndfieldGachaGUI.exe EndfieldGachaGUI.cpp -static -lgdiplus -lshell32 -lgdi32 -luser32
注：更新请搜索注释“//更新修改”
*/
#define main EndfieldGachaConsoleMain
#include "EndfieldGacha.cpp"
#undef main

#include <windows.h>
#include <gdiplus.h>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

// 控件ID
#define IDC_VERSION   1001
#define IDC_POOL      1002
#define IDC_INFO      1003
#define IDC_COUNT     1004
#define IDC_DRAW1     1005
#define IDC_DRAW10    1006
#define IDC_DRAWCOUNT 1007
#define IDC_RESULT    1008
#define IDC_STATUS    1009
#define IDC_DECLARE   1010
#define IDC_STORE     1011
#define IDC_ART       1012
#define IDC_SAVE      1013
#define IDC_ARTLIST   1014
#define IDC_ARTNAME   1015
#define IDC_ARTOPEN   1016
#define IDC_ARTCLOSE  1017
#define IDC_TEXTTEXT  1018
#define IDC_TEXTCLOSE 1019

// 窗口尺寸（逻辑像素）
#define WIN_W   1170
#define WIN_H   750
#define ART_W   1000
#define ART_H   640
#define TEXT_W  780
#define TEXT_H  560

HINSTANCE g_hInst;
HWND g_hMain, g_hArt, g_hText;
HWND hVersion, hPool, hInfo, hCount, hResult, hStatus;
HFONT g_hFont;
double g_scale = 1.0;
int g_vid = 0, g_pid = 0;                     // 当前版本/卡池下标
int gSmall = 80, gBig = 120, gS5 = 10;        // 保底基线（切换卡池时重置）
int g_artSel = -1;
Gdiplus::Image* g_artImage = NULL;
ULONG_PTR g_gdiToken = 0;

//更新修改
//按DPI缩放逻辑坐标
int S(int v)
{
    return (int)(v * g_scale + 0.5);
}

//内核字符串为UTF-8，转成宽字符显示
wstring U8(const string& s)
{
    if(s.empty())
        return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if(n <= 0)
        return L"";
    wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

//创建子控件
HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HWND parent)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
        parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    if(g_hFont)
        SendMessageW(c, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    return c;
}

//星级颜色：7/6星橙色、5星黄色、4星紫色；消息用蓝灰
COLORREF StarRgb(int star)
{
    if(star >= 6) return RGB(230, 110, 0);
    if(star == 5) return RGB(205, 165, 0);
    if(star == 4) return RGB(130, 60, 190);
    return RGB(60, 90, 160);
}

//更新修改
//卡池信息文本（按星级列出角色）
wstring BuildInfoText()
{
    if(g_vid < 0 || g_vid >= (int)Version.size())
        return L"";
    VERSION& v = Version[g_vid];
    if(g_pid < 0 || g_pid >= (int)v.Pool.size())
        return L"";
    VERSION::POOL& p = v.Pool[g_pid];
    wstringstream ss;
    ss << L"版本：" << U8(v.Id) << L" " << U8(v.Name) << L"（" << U8(v.Time) << L"）\r\n";
    ss << L"卡池：" << U8(p.Name) << L"（" << U8(p.Time) << L"）  类型 " << p.PoolType;
    if(p.PoolType == 1) ss << L"（普通UP）";
    else if(p.PoolType == 2) ss << L"（常驻）";
    else if(p.PoolType == 3) ss << L"（集中复刻）";
    ss << L"\r\n";
    const wchar_t* tierName[4] = {L"4星", L"5星", L"6星常驻", L"6星UP"};
    for(int st = 7; st >= 4; st--)
    {
        if(p.CharacterCnt[st] <= 0) continue;
        ss << tierName[st - 4] << L"（" << p.CharacterCnt[st] << L"）：";
        for(size_t k = 0; k < p.Character[st].size(); k++)
            ss << U8(p.Character[st][k]) << L" ";
        ss << L"\r\n";
    }
    return ss.str();
}

//更新修改
//状态栏：资源、保底、统计、特殊凭证
void UpdateStatus()
{
    int kinds = 0;
    long long total = 0;
    for(map<string,long long>::iterator it = CharacterCnt.begin(); it != CharacterCnt.end(); ++it)
        if(it->second > 0) { kinds++; total += it->second; }
    wstringstream ss;
    ss << L"累计消耗嵌晶玉：" << Oroberyl << L"    累计武库配额：" << ArsenalTicket
       << L"    寻访情报书：" << HeadHuntingDossier << L"\r\n";
    ss << L"剩余大保底：" << gBig << L" 抽    剩余小保底：" << gSmall
       << L" 抽    剩余5星保底：" << gS5 << L" 抽\r\n";
    ss << L"已获得角色：" << kinds << L" 种 / " << total << L" 个\r\n";
    bool haveSpecial = false;
    for(size_t i = 0; i < Version.size(); i++)
        for(size_t j = 0; j < Version[i].Pool.size(); j++)
        {
            VERSION::POOL& p = Version[i].Pool[j];
            if(p.PoolType != 3 || p.SpecialThing.name.empty()) continue;
            if(!haveSpecial) { ss << L"特殊调用凭证："; haveSpecial = true; }
            ss << U8(p.SpecialThing.name) << L"×" << p.SpecialThing.Cnt << L"  ";
        }
    if(!haveSpecial) ss << L"特殊调用凭证：暂无";
    SetWindowTextW(hStatus, ss.str().c_str());
}

//更新修改
//刷新卡池下拉与信息（切换版本/卡池时）
void RebuildPoolCombo()
{
    SendMessageW(hPool, CB_RESETCONTENT, 0, 0);
    if(g_vid < 0 || g_vid >= (int)Version.size()) return;
    VERSION& v = Version[g_vid];
    for(size_t j = 0; j < v.Pool.size(); j++)
    {
        wstringstream ss;
        ss << U8(v.Pool[j].Name) << L"（类型" << v.Pool[j].PoolType << L"）";
        SendMessageW(hPool, CB_ADDSTRING, 0, (LPARAM)ss.str().c_str());
    }
    if(!v.Pool.empty()) SendMessageW(hPool, CB_SETCURSEL, 0, 0);
}

void RefreshPool()
{
    if(g_vid < 0 || g_vid >= (int)Version.size()) return;
    VERSION& v = Version[g_vid];
    g_pid = (int)SendMessageW(hPool, CB_GETCURSEL, 0, 0);
    if(g_pid < 0 || g_pid >= (int)v.Pool.size()) g_pid = 0;
    VERSION::POOL& p = v.Pool[g_pid];
    gSmall = 80;                       // 进入卡池时重置保底
    gBig = p.FirstUp ? 120 : 240;
    gS5 = 10;
    SetWindowTextW(hInfo, BuildInfoText().c_str());
    UpdateStatus();
}

//更新修改
//把一条抽卡结果/消息写入列表（按星级着色，最多保留最近2000行）
void AddResult(const PULLITEM& it)
{
    wstring line = U8(it.text);
    while(!line.empty() && (line[0] == L'\n' || line[0] == L'\r'))
        line.erase(line.begin());
    int idx = (int)SendMessageW(hResult, LB_ADDSTRING, 0, (LPARAM)line.c_str());
    if(idx >= 0)
        SendMessageW(hResult, LB_SETITEMDATA, idx, (it.type == 0) ? it.star : 0);
    while(SendMessageW(hResult, LB_GETCOUNT, 0, 0) > 2000)
        SendMessageW(hResult, LB_DELETESTRING, 0, 0);
    int cnt = (int)SendMessageW(hResult, LB_GETCOUNT, 0, 0);
    if(cnt > 0)
        SendMessageW(hResult, LB_SETTOPINDEX, cnt - 1, 0);
    SendMessageW(hResult, LB_SETCURSEL, (WPARAM)-1, 0);   // 不选中，保证星级颜色正常显示
}

//更新修改
//执行一次抽卡：内核 DoPulls 出结果，界面负责显示与保存
void DoPullGUI(int times)
{
    if(g_vid < 0 || g_vid >= (int)Version.size()) return;
    VERSION& v = Version[g_vid];
    if(g_pid < 0 || g_pid >= (int)v.Pool.size()) return;
    VERSION::POOL& p = v.Pool[g_pid];

    vector<PULLITEM> items = DoPulls(p, gSmall, gBig, gS5, times);
    for(size_t i = 0; i < items.size(); i++)
    {
        if(items[i].type == 0)
            GachaHistory.push({v.Id, p.Name, items[i].name, items[i].star});
        AddResult(items[i]);
    }
    SaveHistory();                       // 追加写入历史
    ReadHistory();                       // 重新统计已获得角色（内部会清空 CharacterCnt）
    while(!GachaHistory.empty()) GachaHistory.pop();
    SaveSource();                        // 保存资源与特殊凭证
    SetWindowTextW(hInfo, BuildInfoText().c_str());
    UpdateStatus();
}

//更新修改
//仓库文本：已获得角色 + 特殊调用凭证 + 资源
wstring BuildStoreText()
{
    wstringstream ss;
    ss << L"累计消耗嵌晶玉：" << Oroberyl << L"    累计武库配额：" << ArsenalTicket
       << L"    寻访情报书：" << HeadHuntingDossier << L"\r\n\r\n";
    ss << L"已获得角色：\r\n";
    bool any = false;
    for(size_t i = 0; i < AllCharacterList.size(); i++)
    {
        CHARACTER& c = AllCharacterList[i];
        long long n = CharacterCnt[c.Chinese];
        if(n <= 0) continue;
        any = true;
        ss << L"  " << c.star << L"星  " << U8(c.Chinese) << L" × " << n << L"\r\n";
    }
    if(!any) ss << L"  （暂无）\r\n";
    ss << L"\r\n特殊调用凭证：\r\n";
    any = false;
    for(size_t i = 0; i < Version.size(); i++)
        for(size_t j = 0; j < Version[i].Pool.size(); j++)
        {
            VERSION::POOL& p = Version[i].Pool[j];
            if(p.PoolType != 3 || p.SpecialThing.name.empty()) continue;
            any = true;
            ss << L"  " << U8(Version[i].Id) << L" " << U8(Version[i].Name) << L" "
               << U8(p.Name) << L" " << U8(p.SpecialThing.name) << L" " << p.SpecialThing.Cnt << L"\r\n";
        }
    if(!any) ss << L"  （暂无）\r\n";
    return ss.str();
}

//立绘加载与绘制
void LoadArtImage(int idx)
{
    if(g_artImage) { delete g_artImage; g_artImage = NULL; }
    if(idx < 0 || idx >= (int)AllCharacterList.size()) return;
    string path = GetImagePath(AllCharacterList[idx].English);   // 已按 exe 目录拼接
    wstring wp(path.begin(), path.end());                        // 项目路径为 ASCII，按字节转宽即可
    Gdiplus::Image* img = Gdiplus::Image::FromFile(wp.c_str());
    if(img && img->GetLastStatus() == Gdiplus::Ok)
        g_artImage = img;
    else
    {
        delete img;
        g_artImage = NULL;
    }
}

void PaintArtImage(HDC hdc)
{
    RECT rc;
    rc.left = S(324); rc.top = S(40); rc.right = S(984); rc.bottom = S(556);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if(w <= 0 || h <= 0) return;

    // 双缓冲：先画到内存位图再整块贴回，避免闪烁与残影
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldObj = SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
    RECT r0 = {0, 0, w, h};
    FillRect(mem, &r0, bg);
    DeleteObject(bg);

    if(!g_artImage)
    {
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, RGB(120, 120, 120));
        RECT t = {0, 0, w, h};
        DrawTextW(mem, L"（未找到立绘图片）", -1, &t, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    else
    {
        int iw = (int)g_artImage->GetWidth();
        int ih = (int)g_artImage->GetHeight();
        if(iw > 0 && ih > 0)
        {
            double k1 = (double)(w - 8) / (double)iw;
            double k2 = (double)(h - 8) / (double)ih;
            double k = (k1 < k2) ? k1 : k2;
            int dw = (int)(iw * k + 0.5);
            int dh = (int)(ih * k + 0.5);

            Gdiplus::Graphics g(mem);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);                 // 抗锯齿
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); // 高质量缩放
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);            // 半像素校正，避免边缘发虚/台阶
            g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
            // 只在目标位置绘制，保留 PNG 的透明通道，边缘平滑过渡
            g.DrawImage(g_artImage, (w - dw) / 2, (h - dh) / 2, dw, dh);
        }
    }

    BitBlt(hdc, rc.left, rc.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldObj);
    DeleteObject(bmp);
    DeleteDC(mem);

    // 边框（画在贴回之后）
    HBRUSH frame = (HBRUSH)GetStockObject(GRAY_BRUSH);
    RECT inner = rc;
    FrameRect(hdc, &inner, frame);
}

//自绘列表框条目
void DrawOwnerItem(const DRAWITEMSTRUCT* dis, bool allowSel)
{
    if(dis->itemID == (UINT)-1) return;
    wchar_t text[512] = {0};
    SendMessageW(dis->hwndItem, LB_GETTEXT, dis->itemID, (LPARAM)text);
    int stars = (int)SendMessageW(dis->hwndItem, LB_GETITEMDATA, dis->itemID, 0);
    COLORREF col = StarRgb(stars);
    bool selected = allowSel && (dis->itemState & ODS_SELECTED);
    if(selected)
        FillRect(dis->hDC, &dis->rcItem, (HBRUSH)(COLOR_HIGHLIGHT + 1));
    else
        FillRect(dis->hDC, &dis->rcItem, (HBRUSH)(COLOR_WINDOW + 1));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, selected ? RGB(255, 255, 255) : col);
    RECT r = dis->rcItem;
    r.left += S(4);
    DrawTextW(dis->hDC, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

void ShowTextWindow(const wchar_t* title, const wstring& text);
void ShowArtWindow();

//文本窗口
LRESULT CALLBACK TextProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    static wstring* buf = NULL;
    switch(msg)
    {
    case WM_CREATE:
        Mk(L"EDIT", L"", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_BORDER,
            12, 12, TEXT_W - 36, TEXT_H - 76, IDC_TEXTTEXT, hwnd);
        Mk(L"BUTTON", L"关闭", BS_PUSHBUTTON, 12, TEXT_H - 54, 110, 32, IDC_TEXTCLOSE, hwnd);
        if(buf)
        {
            SetWindowTextW(GetDlgItem(hwnd, IDC_TEXTTEXT), buf->c_str());
            delete buf;
            buf = NULL;
        }
        return 0;
    case WM_COMMAND:
        if(LOWORD(wParam) == IDC_TEXTCLOSE) DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_hText = NULL;
        return 0;
    case WM_CTLCOLOREDIT:          // 只读 EDIT 走这条
    case WM_CTLCOLORSTATIC:
        if((HWND)lParam == GetDlgItem(hwnd, IDC_TEXTTEXT))
        {
            // EDIT 必须用不透明背景，否则滚动时旧字形不会被擦除，出现文字重叠
            SetBkMode((HDC)wParam, OPAQUE);
            SetBkColor((HDC)wParam, RGB(255, 255, 255));
            SetTextColor((HDC)wParam, RGB(20, 20, 20));
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }
        SetBkMode((HDC)wParam, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    case WM_CTLCOLORBTN:
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

//图鉴窗口
LRESULT CALLBACK ArtProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch(msg)
    {
    case WM_CREATE:
    {
        HWND list = Mk(L"LISTBOX", L"", LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER,
            12, 12, 300, ART_H - 76, IDC_ARTLIST, hwnd);
        for(size_t i = 0; i < AllCharacterList.size(); i++)
        {
            wstringstream ss;
            ss << (i + 1) << L". " << U8(AllCharacterList[i].Chinese) << L"（" << AllCharacterList[i].star << L"星）";
            int idx = (int)SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)ss.str().c_str());
            if(idx >= 0) SendMessageW(list, LB_SETITEMDATA, idx, AllCharacterList[i].star);
        }
        SendMessageW(list, LB_SETITEMHEIGHT, 0, S(22));
        Mk(L"STATIC", L"请选择角色", SS_LEFT, 324, 12, 660, 22, IDC_ARTNAME, hwnd);
        Mk(L"BUTTON", L"用系统看图打开", BS_PUSHBUTTON, 324, ART_H - 54, 180, 32, IDC_ARTOPEN, hwnd);
        Mk(L"BUTTON", L"关闭", BS_PUSHBUTTON, 516, ART_H - 54, 110, 32, IDC_ARTCLOSE, hwnd);
        return 0;
    }
    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if(id == IDC_ARTCLOSE) { DestroyWindow(hwnd); return 0; }
        if(id == IDC_ARTLIST && HIWORD(wParam) == LBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(GetDlgItem(hwnd, IDC_ARTLIST), LB_GETCURSEL, 0, 0);
            if(sel >= 0)
            {
                g_artSel = sel;
                LoadArtImage(sel);
                wstringstream ss;
                ss << (sel + 1) << L". " << U8(AllCharacterList[sel].Chinese) << L"  " << U8(AllCharacterList[sel].English);
                SetWindowTextW(GetDlgItem(hwnd, IDC_ARTNAME), ss.str().c_str());
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if(id == IDC_ARTOPEN && g_artSel >= 0)
        {
            string path = GetImagePath(AllCharacterList[g_artSel].English);
            DWORD attr = GetFileAttributesA(path.c_str());
            if(attr == INVALID_FILE_ATTRIBUTES)
            {
                MessageBoxW(hwnd, L"图片不存在，请确认 CharacterImages 目录。", L"提示", MB_ICONWARNING);
                return 0;
            }
            HINSTANCE ret = ShellExecuteA(NULL, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL);
            if((INT_PTR)ret <= 32)
            {
                wstringstream ss;
                ss << L"无法打开图片（错误代码 " << (INT_PTR)ret << L"）";
                MessageBoxW(hwnd, ss.str().c_str(), L"提示", MB_ICONWARNING);
            }
            return 0;
        }
        return 0;
    }
    case WM_DRAWITEM:
        if(wParam == IDC_ARTLIST)
        {
            DrawOwnerItem((const DRAWITEMSTRUCT*)lParam, true);
            return TRUE;
        }
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintArtImage(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_hArt = NULL;
        if(g_artImage) { delete g_artImage; g_artImage = NULL; }
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        SetBkMode((HDC)wParam, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

//更新修改
//主窗口
LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch(msg)
    {
    case WM_CREATE:
    {
        // 按实际客户区宽度推算缩放比例，保证所有控件都落在窗口内（适配不同 DPI）
        {
            RECT cr;
            GetClientRect(hwnd, &cr);
            if(cr.right > 200) g_scale = (double)cr.right / (double)WIN_W;
            if(g_scale < 0.5 || g_scale > 4.0) g_scale = 1.0;
        }
        if(g_hFont) { DeleteObject(g_hFont); g_hFont = NULL; }
        g_hFont = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        if(!g_hFont) g_hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        //① 选择卡池
        Mk(L"BUTTON", L"① 选择卡池", BS_GROUPBOX, 10, 10, 640, 240, 0, hwnd);
        Mk(L"STATIC", L"版本：", SS_LEFT, 24, 42, 56, 22, 0, hwnd);
        hVersion = Mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 90, 38, 180, 300, IDC_VERSION, hwnd);
        Mk(L"STATIC", L"卡池：", SS_LEFT, 286, 42, 56, 22, 0, hwnd);
        hPool = Mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 344, 38, 294, 400, IDC_POOL, hwnd);
        hInfo = Mk(L"STATIC", L"", SS_LEFT, 24, 70, 614, 170, IDC_INFO, hwnd);
        //② 抽卡
        Mk(L"BUTTON", L"② 抽卡", BS_GROUPBOX, 10, 258, 640, 110, 0, hwnd);
        Mk(L"STATIC", L"抽取次数", SS_LEFT, 24, 288, 72, 20, 0, hwnd);
        hCount = Mk(L"EDIT", L"10", ES_LEFT | ES_NUMBER | WS_BORDER | WS_TABSTOP, 100, 285, 60, 22, IDC_COUNT, hwnd);
        Mk(L"BUTTON", L"抽1次", BS_PUSHBUTTON | WS_TABSTOP, 180, 283, 100, 30, IDC_DRAW1, hwnd);
        Mk(L"BUTTON", L"抽10次", BS_PUSHBUTTON | WS_TABSTOP, 290, 283, 100, 30, IDC_DRAW10, hwnd);
        Mk(L"BUTTON", L"按次数抽", BS_PUSHBUTTON | WS_TABSTOP, 400, 283, 110, 30, IDC_DRAWCOUNT, hwnd);
        Mk(L"BUTTON", L"保存", BS_PUSHBUTTON | WS_TABSTOP, 520, 283, 100, 30, IDC_SAVE, hwnd);
        Mk(L"BUTTON", L"声明", BS_PUSHBUTTON | WS_TABSTOP, 24, 323, 100, 30, IDC_DECLARE, hwnd);
        Mk(L"BUTTON", L"仓库", BS_PUSHBUTTON | WS_TABSTOP, 134, 323, 100, 30, IDC_STORE, hwnd);
        Mk(L"BUTTON", L"角色图鉴", BS_PUSHBUTTON | WS_TABSTOP, 244, 323, 110, 30, IDC_ART, hwnd);
        //③ 状态
        Mk(L"BUTTON", L"③ 状态", BS_GROUPBOX, 10, 378, 640, 200, 0, hwnd);
        hStatus = Mk(L"STATIC", L"", SS_LEFT, 24, 406, 612, 160, IDC_STATUS, hwnd);
        //结果列表
        Mk(L"BUTTON", L"抽卡结果（最多显示最近2000行）", BS_GROUPBOX, 660, 10, 496, 568, 0, hwnd);
        hResult = Mk(L"LISTBOX", L"", LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
            672, 38, 472, 528, IDC_RESULT, hwnd);
        SendMessageW(hResult, LB_SETITEMHEIGHT, 0, S(20));

        //版本下拉
        for(size_t i = 0; i < Version.size(); i++)
        {
            wstringstream ss;
            ss << U8(Version[i].Id) << L" " << U8(Version[i].Name);
            SendMessageW(hVersion, CB_ADDSTRING, 0, (LPARAM)ss.str().c_str());
        }
        SendMessageW(hVersion, CB_SETCURSEL, 0, 0);
        g_vid = 0;
        RebuildPoolCombo();
        RefreshPool();
        return 0;
    }
    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        if(id == IDC_VERSION && code == CBN_SELCHANGE)
        {
            g_vid = (int)SendMessageW(hVersion, CB_GETCURSEL, 0, 0);
            if(g_vid < 0) g_vid = 0;
            RebuildPoolCombo();
            RefreshPool();
            return 0;
        }
        if(id == IDC_POOL && code == CBN_SELCHANGE)
        {
            RefreshPool();
            return 0;
        }
        if(id == IDC_DRAW1) { DoPullGUI(1); return 0; }
        if(id == IDC_DRAW10) { DoPullGUI(10); return 0; }
        if(id == IDC_DRAWCOUNT)
        {
            wchar_t buf[32] = {0};
            GetWindowTextW(hCount, buf, 32);
            int n = _wtoi(buf);
            if(n < 1 || n > 1000)
            {
                MessageBoxW(hwnd, L"抽取次数需填写 1~1000 的整数。", L"输入有误", MB_ICONWARNING);
                return 0;
            }
            DoPullGUI(n);
            return 0;
        }
        if(id == IDC_SAVE)
        {
            SaveSource();
            SaveHistory();
            ReadHistory();
            while(!GachaHistory.empty()) GachaHistory.pop();
            UpdateStatus();
            MessageBoxW(hwnd, L"已保存资源与历史记录。", L"提示", MB_ICONINFORMATION);
            return 0;
        }
        if(id == IDC_DECLARE)
        {
            ShowTextWindow(L"声明",
                L"本软件制作者：爱写作业的好汉（https://space.bilibili.com/3546375050496178）\r\n"
                L"关于《明日方舟：终末地》的一切权利归鹰角网络所有，侵权必删！\r\n"
                L"本工具：卡池信息来源于 https://end.canmoe.com/zh-CN/banner-calendar\r\n"
                L"干员介绍连接至 https://www.fz.wiki/wiki/干员\r\n"
                L"\r\n【抽卡规则摘要】\r\n"
                L"· 基础出率：6星 0.8%（UP 占 50%）、5星 8%、4星 91.2%\r\n"
                L"· 6星保底：80 抽必得；软保底随距上次 6 星次数递增\r\n"
                L"· 5星保底：10 抽内必得 5 星及以上\r\n"
                L"· 角色井：120 抽内必得当期 UP（单池一次）\r\n"
                L"· 特殊凭证：集中复刻卡池每 240 抽发放一次");
            return 0;
        }
        if(id == IDC_STORE)
        {
            ShowTextWindow(L"仓库", BuildStoreText());
            return 0;
        }
        if(id == IDC_ART)
        {
            ShowArtWindow();
            return 0;
        }
        return 0;
    }
    case WM_DRAWITEM:
        if(wParam == IDC_RESULT)
        {
            DrawOwnerItem((const DRAWITEMSTRUCT*)lParam, false);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(20, 20, 20));
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ShowTextWindow(const wchar_t* title, const wstring& text)
{
    if(g_hText)
    {
        SetWindowTextW(g_hText, title);
        SetWindowTextW(GetDlgItem(g_hText, IDC_TEXTTEXT), text.c_str());
        SetForegroundWindow(g_hText);
        return;
    }
    RECT r = {0, 0, S(TEXT_W), S(TEXT_H)};
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
    g_hText = CreateWindowExW(WS_EX_TOOLWINDOW, L"EndfieldTextWnd", title,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top, g_hMain, NULL, g_hInst, NULL);
    if(g_hText)
    {
        SetWindowTextW(GetDlgItem(g_hText, IDC_TEXTTEXT), text.c_str());
        ShowWindow(g_hText, SW_SHOW);
    }
}

void ShowArtWindow()
{
    if(g_hArt)
    {
        SetForegroundWindow(g_hArt);
        return;
    }
    RECT r = {0, 0, S(ART_W), S(ART_H)};
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
    g_hArt = CreateWindowExW(0, L"EndfieldArtWnd", L"角色图鉴",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top, g_hMain, NULL, g_hInst, NULL);
    if(g_hArt)
        ShowWindow(g_hArt, SW_SHOW);
}

//更新修改
//程序入口
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    g_hInst = hInstance;
    SetProcessDPIAware();
    HDC screen = GetDC(NULL);
    if(screen)
    {
        g_scale = (double)GetDeviceCaps(screen, LOGPIXELSX) / 96.0;
        ReleaseDC(NULL, screen);
    }
    Gdiplus::GdiplusStartupInput gdiInput;
    Gdiplus::GdiplusStartup(&g_gdiToken, &gdiInput, NULL);

    // 读取数据（与控制台版共用同一套读取与校验）
    if(!ReadCharacterList() || !ReadVersionsAndPools() || !ReadSource() || !ReadHistory())
    {
        MessageBoxW(NULL, L"数据文件读取失败！\n请检查 files 目录下的 Character.txt / VersionsAndPools.txt / History.txt / Source.txt。",
            L"错误", MB_ICONERROR);
        Gdiplus::GdiplusShutdown(g_gdiToken);
        return 0;
    }
    while(!GachaHistory.empty()) GachaHistory.pop();   // 历史只用于统计

    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EndfieldGachaMain";
    wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    RegisterClassExW(&wc);
    wc.lpfnWndProc = TextProc;
    wc.lpszClassName = L"EndfieldTextWnd";
    wc.hIcon = NULL;
    RegisterClassExW(&wc);
    wc.lpfnWndProc = ArtProc;
    wc.lpszClassName = L"EndfieldArtWnd";
    RegisterClassExW(&wc);

    RECT r = {0, 0, S(WIN_W), S(WIN_H)};
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    g_hMain = CreateWindowExW(0, L"EndfieldGachaMain", L"终末地抽卡模拟器（图形界面版） v1.6",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top, NULL, NULL, hInstance, NULL);
    if(!g_hMain) return 0;
    ShowWindow(g_hMain, nCmdShow);
    UpdateWindow(g_hMain);

    MSG msg;
    while(GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        if(!IsDialogMessageW(g_hMain, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    SaveSource();
    SaveHistory();
    if(g_hFont) DeleteObject(g_hFont);
    Gdiplus::GdiplusShutdown(g_gdiToken);
    return (int)msg.wParam;
}
