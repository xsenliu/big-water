#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <wtsapi32.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "timer.h"

using namespace Gdiplus;
constexpr UINT WM_TRAY = WM_APP + 1;
enum { ID_SETTINGS=100, ID_PREVIEW, ID_EXIT, ID_SAVE, ID_BROWSE, ID_GATE };
struct Settings {
    int minutes=45, repeat=60, rest=300, opacity=85, size=128, limit=12;
    bool startup=true, detect=true;
    std::wstring image;
} cfg;
HINSTANCE instance;
HWND mainWindow{}, settingsWindow{}, gateWindow{};
HFONT font{};
HICON trayIcon{};
UINT taskbarCreated{};
std::wstring configPath, challenge;
int pendingAction{};
bool locked=false;
uint64_t previousTick{}, lockStarted{};
ReminderTimer timer;
std::vector<HWND> popups;
std::unique_ptr<Bitmap> picture;
HWND fields[10]{};

std::wstring exePath() {
    std::wstring p(32768,L'\0');
    DWORD n=GetModuleFileNameW(nullptr,p.data(),(DWORD)p.size()); p.resize(n); return p;
}
void error(HWND owner,const wchar_t* message) { MessageBoxW(owner,message,L"吨吨水 · 提示",MB_OK|MB_ICONWARNING); }
void loadConfig() {
    PWSTR path{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path))) return;
    std::wstring dir=std::wstring(path)+L"\\BigWater"; CoTaskMemFree(path);
    CreateDirectoryW(dir.c_str(),nullptr); configPath=dir+L"\\settings.ini";
    auto number=[&](const wchar_t* key,int fallback,int low,int high) {
        return std::clamp((int)GetPrivateProfileIntW(L"settings",key,fallback,configPath.c_str()),low,high);
    };
    cfg.minutes=number(L"minutes",45,1,240); cfg.repeat=number(L"repeat",60,5,3600);
    cfg.rest=number(L"rest",300,10,3600); cfg.opacity=number(L"opacity",85,10,100);
    cfg.size=number(L"size",128,48,256); cfg.limit=number(L"limit",12,4,32);
    cfg.startup=number(L"startup",1,0,1)!=0; cfg.detect=number(L"detect",1,0,1)!=0;
    wchar_t image[32768]{}; GetPrivateProfileStringW(L"settings",L"image",L"",image,32768,configPath.c_str()); cfg.image=image;
}
bool startup(bool enabled) {
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS) return false;
    auto command=L"\""+exePath()+L"\"";
    LSTATUS result=enabled ? RegSetValueExW(key,L"BigWater",0,REG_SZ,(const BYTE*)command.c_str(),(DWORD)((command.size()+1)*sizeof(wchar_t))) : RegDeleteValueW(key,L"BigWater");
    RegCloseKey(key); return result==ERROR_SUCCESS || (!enabled && result==ERROR_FILE_NOT_FOUND);
}
bool saveConfig(const Settings& s) {
    if(configPath.empty()) return false;
    auto temp=configPath+L".tmp";
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    std::wstring text=L"\xFEFF[settings]\r\n";
    auto add=[&](const wchar_t* k,int v){text+=std::wstring(k)+L"="+std::to_wstring(v)+L"\r\n";};
    add(L"minutes",s.minutes);add(L"repeat",s.repeat);add(L"rest",s.rest);add(L"opacity",s.opacity);add(L"size",s.size);add(L"limit",s.limit);add(L"startup",s.startup);add(L"detect",s.detect);
    text+=L"image="+s.image+L"\r\n";
    DWORD written{}, bytes=(DWORD)(text.size()*sizeof(wchar_t));
    bool ok=WriteFile(f,text.data(),bytes,&written,nullptr)&&written==bytes;
    if(ok) ok=FlushFileBuffers(f)!=FALSE;
    CloseHandle(f);
    if(ok) ok=MoveFileExW(temp.c_str(),configPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!ok) DeleteFileW(temp.c_str());
    return ok;
}
std::unique_ptr<Bitmap> loadPicture(const Settings& s) {
    if(s.image.empty()) return {};
    // Decode once and retain only a small, scaled bitmap; release the source file.
    Bitmap source(s.image.c_str());
    if(source.GetLastStatus()!=Ok || !source.GetWidth() || !source.GetHeight() || source.GetWidth()>8192 || source.GetHeight()>8192) return {};
    auto target=std::make_unique<Bitmap>(s.size,s.size,PixelFormat32bppPARGB);
    Graphics g(target.get()); g.Clear(Color(0,0,0,0)); g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    double scale=std::min((double)s.size/source.GetWidth(),(double)s.size/source.GetHeight());
    int w=(int)(source.GetWidth()*scale), h=(int)(source.GetHeight()*scale);
    if(g.DrawImage(&source,(s.size-w)/2,(s.size-h)/2,w,h)!=Ok) return {};
    return target;
}
void drawDuck(Graphics& g,int size) {
    // Code-native pixel art: a little duck holding a water cup.
    g.SetSmoothingMode(SmoothingModeNone); g.ScaleTransform(size/32.0f,size/32.0f);
    auto block=[&](int x,int y,int w,int h,Color c){SolidBrush b(c);g.FillRectangle(&b,x,y,w,h);};
    Color outline(255,58,53,70), yellow(255,255,219,91), light(255,255,241,157);
    block(7,3,15,2,outline);block(5,5,19,13,outline);block(3,16,24,11,outline);block(6,27,18,2,outline);
    block(7,5,15,12,yellow);block(5,18,20,8,yellow);block(8,6,7,3,light);
    block(10,11,2,3,outline);block(19,11,2,3,outline);
    block(12,15,8,3,Color(255,249,140,66));block(7,15,3,2,Color(255,255,161,139));
    block(15,20,11,9,outline);block(17,21,7,6,Color(255,99,210,234));block(18,21,2,5,Color(255,221,252,255));
    block(5,21,8,3,light);block(9,29,4,2,Color(255,249,140,66));
}
void paintPopup(HWND hwnd,int size,int alpha) {
    HDC screen=GetDC(nullptr), dc=CreateCompatibleDC(screen);
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=size;bi.bmiHeader.biHeight=-size;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    void* bits{};HBITMAP bitmap=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(bitmap) {
        auto old=SelectObject(dc,bitmap);
        {
            Bitmap surface(size,size,size*4,PixelFormat32bppPARGB,(BYTE*)bits);Graphics g(&surface);g.Clear(Color(0,0,0,0));
            if(picture) g.DrawImage(picture.get(),0,0,size,size); else drawDuck(g,size);
        }
        POINT source{}; SIZE dimensions{size,size};BLENDFUNCTION blend{AC_SRC_OVER,0,(BYTE)(alpha*255/100),AC_SRC_ALPHA};
        UpdateLayeredWindow(hwnd,screen,nullptr,&dimensions,dc,&source,0,&blend,ULW_ALPHA);
        SelectObject(dc,old);DeleteObject(bitmap);
    }
    DeleteDC(dc);ReleaseDC(nullptr,screen);
}
void clearPopups() {for(auto w:popups)DestroyWindow(w);popups.clear();}
void addPopup(bool preview=false) {
    if(popups.size()>=(size_t)cfg.limit)return;
    POINT cursor{};GetCursorPos(&cursor);MONITORINFO mi{sizeof(mi),{},{},0};GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT r=mi.rcWork;int size=std::min({cfg.size,(int)(r.right-r.left)/4,(int)(r.bottom-r.top)/4});
    int n=(int)popups.size(),edge=n%4,slot=n/4;
    int slots=(cfg.limit+3)/4;
    int x=r.left+8,y=r.top+8;
    if(edge==0 || edge==2) {x=r.left+8+(int)((r.right-r.left-size-16)*(slot+1.0)/(slots+1)); y=edge==0?r.top+8:r.bottom-size-8;}
    else {y=r.top+8+(int)((r.bottom-r.top-size-16)*(slot+1.0)/(slots+1));x=edge==1?r.right-size-8:r.left+8;}
    HWND w=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,L"BigWaterOverlay",L"该喝水啦",WS_POPUP,x,y,size,size,nullptr,nullptr,instance,nullptr);
    if(w){paintPopup(w,size,cfg.opacity);ShowWindow(w,SW_SHOWNOACTIVATE);popups.push_back(w);if(preview)SetTimer(w,2,5000,nullptr);}
}
void tray(bool add) {
    NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=mainWindow;n.uID=1;n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;n.uCallbackMessage=WM_TRAY;n.hIcon=trayIcon;
    wcscpy_s(n.szTip,L"吨吨水 · 右键设置 / 连续休息后清除提醒");
    Shell_NotifyIconW(add?NIM_ADD:NIM_MODIFY,&n);
}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0) {
    HWND c=CreateWindowExW(wcscmp(cls,L"EDIT")==0?WS_EX_CLIENTEDGE:0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,(HMENU)(INT_PTR)id,instance,nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
std::wstring value(HWND w) {int n=GetWindowTextLengthW(w);std::wstring s(n+1,L'\0');GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;}
LRESULT CALLBACK GateEdit(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(m==WM_PASTE || m==WM_COPY || m==WM_CUT || m==WM_CONTEXTMENU || m==WM_DROPFILES) return 0;
    if(m==WM_KEYDOWN && ((GetKeyState(VK_CONTROL)&0x8000) && (w=='V'||w=='C'||w=='X'||w==VK_INSERT)))return 0;
    if(m==WM_KEYDOWN && w==VK_INSERT && (GetKeyState(VK_SHIFT)&0x8000))return 0;
    return DefSubclassProc(h,m,w,l);
}
void openSettings();
LRESULT CALLBACK GateProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    switch(m) {
    case WM_CREATE: {
        control(h,L"STATIC",L"请手动输入下方整句话（禁止复制和粘贴）：",0,24,20,460,25);
        control(h,L"STATIC",challenge.c_str(),0,24,55,470,30);
        HWND edit=control(h,L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,24,95,460,32,200);
        SendMessageW(edit,EM_SETLIMITTEXT,100,0);SetWindowSubclass(edit,GateEdit,1,0);
        control(h,L"BUTTON",L"确认",BS_DEFPUSHBUTTON|WS_TABSTOP,280,145,95,32,ID_GATE);
        control(h,L"BUTTON",L"取消",WS_TABSTOP,389,145,95,32,IDCANCEL);SetFocus(edit);return 0;
    }
    case WM_COMMAND:
        if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}
        if(LOWORD(w)==ID_GATE) {
            if(value(GetDlgItem(h,200))!=challenge){error(h,L"输入不一致，请手动输入完整句子及末尾数字。");return 0;}
            int action=pendingAction;DestroyWindow(h);
            if(action==ID_EXIT)DestroyWindow(mainWindow);else openSettings();return 0;
        }break;
    case WM_DESTROY:gateWindow=nullptr;return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
void gate(int action) {
    if(gateWindow){SetForegroundWindow(gateWindow);return;}
    if(settingsWindow){SetForegroundWindow(settingsWindow);return;}
    pendingAction=action;
    challenge=L"我已经认真考虑过喝水和休息了 "+std::to_wstring(1000+GetTickCount64()%9000);
    gateWindow=CreateWindowExW(WS_EX_DLGMODALFRAME,L"BigWaterGate",action==ID_EXIT?L"确认退出吨吨水":L"解锁设置",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU, CW_USEDEFAULT,CW_USEDEFAULT,530,230,mainWindow,nullptr,instance,nullptr);
    ShowWindow(gateWindow,SW_SHOW);SetForegroundWindow(gateWindow);SetFocus(GetDlgItem(gateWindow,200));
}
LRESULT CALLBACK SettingsProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    switch(m) {
    case WM_CREATE: {
        control(h,L"STATIC",L"吨吨水  /  让喝水和休息成为习惯",0,24,18,500,28);
        const wchar_t* labels[]={L"喝水间隔（分钟，1–240）",L"追加提醒（秒，5–3600）",L"连续休息（秒，10–3600）",L"图片不透明度（%，10–100）",L"图片尺寸（像素，48–256）",L"最多提醒图片（4–32）"};
        int nums[]={cfg.minutes,cfg.repeat,cfg.rest,cfg.opacity,cfg.size,cfg.limit};
        for(int i=0;i<6;i++) {control(h,L"STATIC",labels[i],0,24,62+i*38,310,26);fields[i]=control(h,L"EDIT",std::to_wstring(nums[i]).c_str(),ES_NUMBER|WS_TABSTOP,350,58+i*38,145,28);SendMessageW(fields[i],EM_SETLIMITTEXT,5,0);}
        fields[6]=control(h,L"BUTTON",L"登录 Windows 时自动启动",BS_AUTOCHECKBOX|WS_TABSTOP,24,292,470,28);SendMessageW(fields[6],BM_SETCHECK,cfg.startup?BST_CHECKED:BST_UNCHECKED,0);
        fields[7]=control(h,L"BUTTON",L"仅检测到操作活动时累计喝水计时",BS_AUTOCHECKBOX|WS_TABSTOP,24,327,470,28);SendMessageW(fields[7],BM_SETCHECK,cfg.detect?BST_CHECKED:BST_UNCHECKED,0);
        control(h,L"STATIC",L"提醒图片（留空使用内置像素小鸭）",0,24,368,470,24);
        fields[8]=control(h,L"EDIT",cfg.image.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,24,398,365,30);
        control(h,L"BUTTON",L"选择…",WS_TABSTOP,401,398,94,30,ID_BROWSE);
        control(h,L"STATIC",L"提醒不会抢焦点或挡住鼠标。持续操作时追加图片；\n达到连续休息时长后统一消失。保存后重新开始计时。",0,24,445,475,48);
        control(h,L"BUTTON",L"保存设置",BS_DEFPUSHBUTTON|WS_TABSTOP,280,511,105,34,ID_SAVE);
        control(h,L"BUTTON",L"取消",WS_TABSTOP,399,511,95,34,IDCANCEL);return 0;
    }
    case WM_COMMAND:
        if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}
        if(LOWORD(w)==ID_BROWSE) {
            wchar_t path[32768]{};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=h;ofn.lpstrFilter=L"图片 (PNG/JPEG/BMP/GIF)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0\0";ofn.lpstrFile=path;ofn.nMaxFile=32768;ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
            if(GetOpenFileNameW(&ofn))SetWindowTextW(fields[8],path);
            return 0;
        }
        if(LOWORD(w)==ID_SAVE) {
            Settings next=cfg;int* nums[]={&next.minutes,&next.repeat,&next.rest,&next.opacity,&next.size,&next.limit};int lows[]={1,5,10,10,48,4},highs[]={240,3600,3600,100,256,32};
            for(int i=0;i<6;i++){auto s=value(fields[i]);wchar_t* end{};long n=wcstol(s.c_str(),&end,10);if(s.empty()||*end||n<lows[i]||n>highs[i]){error(h,L"请按标注范围填写有效数字。");SetFocus(fields[i]);return 0;}*nums[i]=(int)n;}
            next.startup=SendMessageW(fields[6],BM_GETCHECK,0,0)==BST_CHECKED;next.detect=SendMessageW(fields[7],BM_GETCHECK,0,0)==BST_CHECKED;next.image=value(fields[8]);
            auto img=loadPicture(next);if(!next.image.empty()&&!img){error(h,L"无法读取图片。请选择有效图片，宽高均不得超过 8192 像素。");return 0;}
            if(!startup(next.startup)){error(h,L"无法更新当前用户的开机启动设置。");return 0;}
            if(!saveConfig(next)){startup(cfg.startup);error(h,L"无法保存设置，请检查本地应用数据目录的写入权限。");return 0;}
            cfg=next;picture=std::move(img);clearPopups();timer.reset();previousTick=GetTickCount64();DestroyWindow(h);return 0;
        }break;
    case WM_DESTROY:settingsWindow=nullptr;return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
void openSettings() {
    settingsWindow=CreateWindowExW(WS_EX_DLGMODALFRAME,L"BigWaterSettings",L"吨吨水 · 设置",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,540,600,mainWindow,nullptr,instance,nullptr);
    ShowWindow(settingsWindow,SW_SHOW);SetForegroundWindow(settingsWindow);
}
LRESULT CALLBACK OverlayProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(m==WM_NCHITTEST)return HTTRANSPARENT;
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_TIMER){popups.erase(std::remove(popups.begin(),popups.end(),h),popups.end());DestroyWindow(h);return 0;}
    return DefWindowProcW(h,m,w,l);
}
LRESULT CALLBACK MainProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(taskbarCreated && m==taskbarCreated){tray(true);return 0;}
    switch(m) {
    case WM_TRAY:
        if(l==WM_RBUTTONUP || l==WM_CONTEXTMENU) {
            HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,ID_SETTINGS,L"设置…（需手动输入确认）");AppendMenuW(menu,timer.count?MF_GRAYED:MF_STRING,ID_PREVIEW,L"预览图片（5 秒）");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,ID_EXIT,L"退出…（需手动输入确认）");
            POINT p{};GetCursorPos(&p);SetForegroundWindow(h);int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,h,nullptr);DestroyMenu(menu);PostMessageW(h,WM_NULL,0,0);
            if(id==ID_SETTINGS||id==ID_EXIT)gate(id);else if(id==ID_PREVIEW)addPopup(true);
        } else if(l==WM_LBUTTONDBLCLK)gate(ID_SETTINGS);
        return 0;
    case WM_TIMER: {
        auto now=GetTickCount64();auto delta=now-previousTick;previousTick=now;
        if(locked)return 0;
        // A long scheduling gap (sleep/hibernate) is not reliable input evidence.
        if(delta>10000){
            if(delta>=(uint64_t)cfg.rest*1000){clearPopups();timer.reset();}
            delta=0;
        }
        LASTINPUTINFO input{sizeof(input),0};if(!GetLastInputInfo(&input))return 0;
        DWORD idle=GetTickCount()-input.dwTime;
        auto event=timer.tick(delta,idle,(uint64_t)cfg.minutes*60000,(uint64_t)cfg.repeat*1000,(uint64_t)cfg.rest*1000,cfg.detect,cfg.limit);
        if(event==ReminderTimer::Event::Clear)clearPopups();
        if(event==ReminderTimer::Event::Add){if(timer.count==1)clearPopups();addPopup();}
        return 0;
    }
    case WM_WTSSESSION_CHANGE:
        if(w==WTS_SESSION_LOCK){locked=true;lockStarted=GetTickCount64();}
        if(w==WTS_SESSION_UNLOCK){locked=false;previousTick=GetTickCount64();if(previousTick-lockStarted>=(uint64_t)cfg.rest*1000){clearPopups();timer.reset();}}
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE: {
        clearPopups();for(unsigned i=0;i<timer.count;i++)addPopup();return 0;
    }
    case WM_QUERYENDSESSION:return TRUE;
    case WM_CLOSE:gate(ID_EXIT);return 0;
    case WM_DESTROY: {
        KillTimer(h,1);WTSUnRegisterSessionNotification(h);clearPopups();NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=h;n.uID=1;Shell_NotifyIconW(NIM_DELETE,&n);PostQuitMessage(0);return 0;
    }
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR,int) {
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\BigWater.SingleInstance");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS){if(mutex)CloseHandle(mutex);return 0;}
    instance=app;SetProcessDPIAware();
    GdiplusStartupInput input;ULONG_PTR token{};if(GdiplusStartup(&token,&input,nullptr)!=Ok){CloseHandle(mutex);return 1;}
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
    font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    {Bitmap icon(32,32,PixelFormat32bppARGB);{Graphics g(&icon);g.Clear(Color(0,0,0,0));drawDuck(g,32);}icon.GetHICON(&trayIcon);}
    auto registerClass=[&](const wchar_t* name,WNDPROC proc){WNDCLASSEXW c{};c.cbSize=sizeof(c);c.hInstance=app;c.lpfnWndProc=proc;c.lpszClassName=name;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hIcon=trayIcon;c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);return RegisterClassExW(&c)!=0;};
    if(!registerClass(L"BigWaterMain",MainProc)||!registerClass(L"BigWaterOverlay",OverlayProc)||!registerClass(L"BigWaterSettings",SettingsProc)||!registerClass(L"BigWaterGate",GateProc)){DestroyIcon(trayIcon);DeleteObject(font);GdiplusShutdown(token);CloseHandle(mutex);return 1;}
    loadConfig();picture=loadPicture(cfg);
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    mainWindow=CreateWindowExW(WS_EX_TOOLWINDOW,L"BigWaterMain",L"吨吨水",WS_POPUP,0,0,0,0,nullptr,nullptr,app,nullptr);
    if(mainWindow){
        tray(true);WTSRegisterSessionNotification(mainWindow,NOTIFY_FOR_THIS_SESSION);
        if(!startup(cfg.startup))error(mainWindow,L"无法设置开机启动，应用仍可正常使用。请在托盘设置中重试。");
        if(!cfg.image.empty()&&!picture)error(mainWindow,L"自定义图片不可用，已临时使用内置像素小鸭。");
        previousTick=GetTickCount64();SetTimer(mainWindow,1,1000,nullptr);
        MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){HWND dialog=gateWindow?gateWindow:settingsWindow;if(dialog&&IsDialogMessageW(dialog,&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    picture.reset();DestroyIcon(trayIcon);DeleteObject(font);GdiplusShutdown(token);CloseHandle(mutex);return 0;
}
