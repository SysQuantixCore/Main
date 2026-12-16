#include "stdafx.h"
#include "gfx/GfxConfig.h"
#include "resource.h"
#include "ThemidaSDK.h"

#include "UIMng.h"
#include "Nprotect.h"
#include "UIWindows.h"
#include "ScaleForm.h"
#include "wsclientinline.h"
#include "NewUISystem.h"
#include "ConnectVersionHex.h"
#include "WINHANDLE.h"
#include "steady_clock.h"
#include "./ExternalObject/leaf/regkey.h"

namespace
{
	DWORD GetWindowStyleForMode(mu_uint8 mode)
	{
		if (mode == WINDOW_MODE_WINDOWED)
			return WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_BORDER | WS_CLIPCHILDREN;

		// Fullscreen exclusivo e borderless usam a janela sem moldura.
		return WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN;
	}

	bool IsDisplayModeSupported(mu_uint32 width, mu_uint32 height)
	{
		DEVMODE dm = {};
		dm.dmSize = sizeof(dm);

		for (DWORD i = 0; EnumDisplaySettings(NULL, i, &dm); ++i)
		{
			if (dm.dmPelsWidth == width && dm.dmPelsHeight == height)
				return true;
		}

		return false;
	}

	void CenterWindowInWorkArea(HWND hWnd, int width, int height, int& x, int& y)
	{
		RECT rcWork = { 0, 0, (LONG)GetSystemMetrics(SM_CXSCREEN), (LONG)GetSystemMetrics(SM_CYSCREEN) };

		HMONITOR hMonitor = MonitorFromWindow(hWnd,
			(hWnd == NULL) ? MONITOR_DEFAULTTOPRIMARY : MONITOR_DEFAULTTONEAREST);
		MONITORINFO mi = {};
		mi.cbSize = sizeof(mi);

		if (hMonitor && GetMonitorInfo(hMonitor, &mi))
			rcWork = mi.rcWork;

		const int workWidth = rcWork.right - rcWork.left;
		const int workHeight = rcWork.bottom - rcWork.top;

		x = rcWork.left + (workWidth - width) / 2;
		y = rcWork.top + (workHeight - height) / 2;

		// Se a janela for maior que a area util, ancora no canto superior/esquerdo
		// para nao esconder a barra de titulo fora da tela.
		if (width <= workWidth)
		{
			if (x < rcWork.left)
				x = rcWork.left;
			else if (x + width > rcWork.right)
				x = rcWork.right - width;
		}
		else
		{
			x = rcWork.left;
		}

		if (height <= workHeight)
		{
			if (y < rcWork.top)
				y = rcWork.top;
			else if (y + height > rcWork.bottom)
				y = rcWork.bottom - height;
		}
		else
		{
			y = rcWork.top;
		}
	}
}

CWINHANDLE::CWINHANDLE()
{
	hWnd = NULL;
	WndMode = true;
	Borderless = false;
	WndActive = false;
	WndIconic = false;
	hInstance = NULL;
	wndIndex = 0;
	Shell_NotifyIcon(NIM_DELETE, &nid);


	iWinWidth = 1024;
	iWinHight = 600;
}

CWINHANDLE::~CWINHANDLE()
{
	this->Release();
}

void CWINHANDLE::Release()
{
	if (nid.cbSize != 0)
		Shell_NotifyIcon(NIM_DELETE, &nid);

	//if (this->hWnd)
	//{
	//	DestroyWindow(this->hWnd);
	//	this->hWnd = NULL;
	//}
}

HWND CWINHANDLE::Create(HINSTANCE hCurrentInst, mu_uint32 RenderSizeX, mu_uint32 RenderSizeY)
{
	WNDCLASS wc = {};

	const char* windowName = GMProtect->GetWindowName();

	this->SetInstance(hCurrentInst);

	if (!GetClassInfo(hCurrentInst, windowName, &wc))
	{
		wc.style = CS_OWNDC | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = CWINHANDLE::WndProc;
		wc.cbClsExtra = 0;
		wc.cbWndExtra = 0;
		wc.hInstance = hCurrentInst;
		wc.hIcon = LoadIcon(hCurrentInst, (LPCTSTR)IDI_ICON1);
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
		wc.lpszMenuName = NULL;
		wc.lpszClassName = windowName;
		RegisterClass(&wc);
	}

	mu_uint32 targetWidth = RenderSizeX;
	mu_uint32 targetHeight = RenderSizeY;
	this->ResolveRenderSize(targetWidth, targetHeight);

	mu_uint8 mode = this->GetWindowMode();

	if (mode == WINDOW_MODE_FULLSCREEN
		&& !this->ApplyFullscreenResolution(targetWidth, targetHeight))
	{
		// Se a resolucao nao for suportada, cai para borderless para nao ficar tela preta.
		this->Borderless = true;
		this->WndMode = true;
		mode = this->GetWindowMode();
		targetWidth = GetSystemMetrics(SM_CXSCREEN);
		targetHeight = GetSystemMetrics(SM_CYSCREEN);
	}

	const DWORD dwStyle = GetWindowStyleForMode(mode);

	if (mode == WINDOW_MODE_WINDOWED)
	{
		RECT rc = { 0, 0, (LONG)targetWidth, (LONG)targetHeight };
		AdjustWindowRect(&rc, dwStyle, FALSE);

		int width = rc.right - rc.left;
		int height = rc.bottom - rc.top;
		int x = 0;
		int y = 0;
		CenterWindowInWorkArea(NULL, width, height, x, y);

		this->hWnd = CreateWindow(
			windowName,
			windowName,
			dwStyle,
			x, y,
			width, height,
			NULL,
			NULL,
			hCurrentInst,
			NULL);
	}
	else
	{
		this->hWnd = CreateWindow(
			windowName,
			windowName,
			dwStyle,
			0, 0,
			targetWidth,
			targetHeight,
			NULL,
			NULL,
			hCurrentInst,
			NULL);

		RenderSizeX = targetWidth;
		RenderSizeY = targetHeight;
	}

	// Sincroniza o tamanho logico com o tamanho real da janela criada.
	this->InitSize(targetWidth, targetHeight);

	// Titulo com o renderer GFX ativo (legacy/modern + versao alvo).
	this->ApplyWindowTitleGfx(gfx::Config::Instance().IsModern());

	nid.cbSize = sizeof(nid);
	nid.hWnd = this->hWnd;
	nid.uID = TRAY_ID_ICON;
	nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	nid.uCallbackMessage = TRAY_ID_MESSAGE;
	strncpy_s(nid.szTip, sizeof(nid.szTip), windowName, _TRUNCATE);
	nid.hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON1));

	if (nid.hIcon == NULL)
	{
		nid.hIcon = LoadIcon(NULL, IDI_APPLICATION); // Icono por defecto
	}

	return this->hWnd;
}

void CWINHANDLE::ApplyWindowTitleGfx(bool bModern, const char* obtainedVersion)
{
	if (!hWnd)
		return;

	// Load() e idempotente: garante que a configuracao (Graphics.ini +
	// linha de comando) ja foi lida antes de montar o titulo.
	gfx::Config::Instance().Load();

	std::string title = GMProtect->GetWindowName();
	title += "  |  GFX: ";
	title += bModern ? "modern" : "legacy";
	title += " (";
	// Sem contexto ativo (ex.: titulo inicial) mostramos a versao pedida;
	// apos criar o contexto, mostramos a versao realmente obtida.
	if (obtainedVersion != nullptr && obtainedVersion[0] != '\0')
		title += obtainedVersion;
	else
		title += gfx::Config::Instance().GetVersionName();
	title += ")";

	SetWindowText(hWnd, title.c_str());
}

void CWINHANDLE::Destroyer()
{
	DestroyImGuiWindow();

#ifdef SHUTDOWN_SCALEFORM_INFO
	gfxinit->runtime_disconnect();
#endif // SHUTDOWN_SCALEFORM_INFO

	DestroyWindow();

#ifdef MAX_INSTANCE_GAME
	GMProtect->runtime_delete_mutex();
#endif // MAX_INSTANCE_GAME
}

void CWINHANDLE::InitSize(mu_uint32 RenderSizeX, mu_uint32 RenderSizeY)
{
	WindowWidth  = RenderSizeX;

	WindowHeight = RenderSizeY;

	// Escala uniforme em todos os modos: preserva a proporcao (evita stretch)
	// e gera barras laterais/vertiais apenas quando a proporcao e diferente.
	const float ratioX = (float)WindowWidth / 640.0f;
	const float ratioY = (float)WindowHeight / 480.0f;
	const float uniformScale = min(ratioX, ratioY);

	g_fScreenRate_x = uniformScale;
	g_fScreenRate_y = uniformScale;

	iWinWidth = ((float)WindowWidth / g_fScreenRate_x);

	iWinHight = ((float)WindowHeight / g_fScreenRate_y);
}

void CWINHANDLE::SetFontSize(mu_uint32 FontSize)
{
	if (FontHeight != FontSize || FontHeight == -1)
	{
		int iFontSize = FontSize - 1;

		SAFE_DELETE_OBJET(g_hFont);
		SAFE_DELETE_OBJET(g_hFontBold);
		SAFE_DELETE_OBJET(g_hFontBig);
		SAFE_DELETE_OBJET(g_hFixFont);

		const char* fontname = res_setting.Getfontfamily();

		g_hFont = CreateFont(iFontSize, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fontname);

		g_hFontBold = CreateFont(iFontSize, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fontname);

		g_hFontBig = CreateFont(iFontSize * 2, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fontname);

		g_hFixFont = CreateFont(12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fontname);

		ResolutionConfig* conf = this->LoadCurrentConfig();

		if (conf->fontsize != FontSize)
		{
			conf->fontsize = FontSize;
		}

		FontHeight = conf->fontsize;
	}
}

void CWINHANDLE::Resize(mu_uint32 RenderSizeX, mu_uint32 RenderSizeY)
{
	if (!this->GethWnd())
		return;

	mu_uint32 width = RenderSizeX;
	mu_uint32 height = RenderSizeY;

	if (width == 0 || height == 0)
		this->ResolveRenderSize(width, height);

	const mu_uint8 mode = this->GetWindowMode();
	const DWORD dwStyle = GetWindowStyleForMode(mode);

	if (mode == WINDOW_MODE_WINDOWED)
	{
		RECT rc = { 0, 0, (LONG)width, (LONG)height };
		AdjustWindowRect(&rc, dwStyle, FALSE);

		int cx = 0;
		int cy = 0;
		CenterWindowInWorkArea(this->GethWnd(), rc.right - rc.left, rc.bottom - rc.top, cx, cy);

		SetWindowPos(this->GethWnd(), HWND_NOTOPMOST, cx, cy, rc.right - rc.left, rc.bottom - rc.top,
			SWP_NOZORDER | SWP_NOACTIVATE);
	}
	else
	{
		SetWindowPos(this->GethWnd(), HWND_TOP, 0, 0, width, height, SWP_NOACTIVATE);
	}

	this->InitSize(width, height);
}

MSG CWINHANDLE::winLoop()
{
	MSG msg = {};

	while (msg.message != WM_QUIT)
	{
		this->UpdateWndActive();

		// Esvaziar toda a fila antes de renderizar. Antes so uma mensagem era
		// despachada por iteracao; em FPS alto isso deixava movimentos/cliques
		// do mouse pendentes e a resposta ficava atrasada.
		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
				break;
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		if (msg.message == WM_QUIT)
			break;

		if (this->CheckWndMode() || this->CheckWndActive())
		{
			Scene(g_hDC);
		}
		else if (!this->CheckWndMode())
		{
			Scene(g_hDC);
		}

		ProtocolCompiler();
		g_pChatRoomSocketList->ProtocolCompile();
	}

	return msg;
}

HWND CWINHANDLE::GethWnd()
{
	return hWnd;
}

void CWINHANDLE::SetInstance(HINSTANCE hInst)
{
	hInstance = hInst;
}

HINSTANCE CWINHANDLE::GetInstance()
{
	return hInstance;
}

void CWINHANDLE::SetWndActive(mu_boolean bActive)
{
	WndActive = bActive;
}

mu_boolean CWINHANDLE::CheckWndActive()
{
	return WndActive;
}

void CWINHANDLE::UpdateWndActive()
{
	WndActive = (GetForegroundWindow() == this->GethWnd());
}

void CWINHANDLE::SetWndMode(mu_boolean bActive)
{
	// Wrapper de compatibilidade: usa os valores legados do registro.
	this->SetWindowMode(bActive ? WINDOW_MODE_WINDOWED : WINDOW_MODE_FULLSCREEN);
}

mu_boolean CWINHANDLE::CheckWndMode()
{
	return WndMode;
}

mu_uint8 CWINHANDLE::GetWindowMode() const
{
	if (!WndMode)
		return WINDOW_MODE_FULLSCREEN;

	return Borderless ? WINDOW_MODE_BORDERLESS : WINDOW_MODE_WINDOWED;
}

mu_boolean CWINHANDLE::CheckBorderless() const
{
	return Borderless;
}

void CWINHANDLE::SetWindowMode(mu_uint8 mode)
{
	if (mode > WINDOW_MODE_BORDERLESS)
		mode = WINDOW_MODE_WINDOWED;

	Borderless = (mode == WINDOW_MODE_BORDERLESS);
	WndMode = (mode != WINDOW_MODE_FULLSCREEN);

	leaf::CRegKey regkey;
	regkey.SetKey(leaf::CRegKey::_HKEY_CURRENT_USER, "SOFTWARE\\Webzen\\Mu2\\Config");
	regkey.WriteDword("WindowMode", mode);

	this->ApplyWindowMode();
}

void CWINHANDLE::ToggleWindowMode()
{
	// Janela -> Borderless -> Fullscreen -> Janela
	mu_uint8 next = WINDOW_MODE_WINDOWED;

	switch (this->GetWindowMode())
	{
	case WINDOW_MODE_WINDOWED:
		next = WINDOW_MODE_BORDERLESS;
		break;
	case WINDOW_MODE_BORDERLESS:
		next = WINDOW_MODE_FULLSCREEN;
		break;
	default:
		next = WINDOW_MODE_WINDOWED;
		break;
	}

	this->SetWindowMode(next);

	leaf::CRegKey regkey;
	regkey.SetKey(leaf::CRegKey::_HKEY_CURRENT_USER, "SOFTWARE\\Webzen\\Mu2\\Config");
	regkey.WriteDword("Resolution", wndIndex);
	m_Resolution = wndIndex;
}

void CWINHANDLE::ResolveRenderSize(mu_uint32& width, mu_uint32& height)
{
	if (this->GetWindowMode() != WINDOW_MODE_BORDERLESS)
	{
		ResolutionConfig* conf = this->LoadCurrentConfig();

		if (conf)
		{
			width = (mu_uint32)conf->width;
			height = (mu_uint32)conf->height;
		}
	}
	else
	{
		width = GetSystemMetrics(SM_CXSCREEN);
		height = GetSystemMetrics(SM_CYSCREEN);
	}

	if (width == 0 || height == 0)
	{
		width = GetSystemMetrics(SM_CXSCREEN);
		height = GetSystemMetrics(SM_CYSCREEN);
	}

	if (this->GetWindowMode() == WINDOW_MODE_FULLSCREEN
		&& !IsDisplayModeSupported(width, height))
	{
		width = GetSystemMetrics(SM_CXSCREEN);
		height = GetSystemMetrics(SM_CYSCREEN);
	}
}

bool CWINHANDLE::ApplyFullscreenResolution(mu_uint32 width, mu_uint32 height)
{
	DEVMODE dm = {};
	dm.dmSize = sizeof(dm);

	if (!EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &dm))
		return false;

	dm.dmPelsWidth = width;
	dm.dmPelsHeight = height;
	dm.dmBitsPerPel = 32;
	dm.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;

	return ChangeDisplaySettings(&dm, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL;
}

void CWINHANDLE::ApplyWindowMode()
{
	if (!hWnd)
		return;

	mu_uint32 width = 0;
	mu_uint32 height = 0;
	this->ResolveRenderSize(width, height);

	mu_uint8 mode = this->GetWindowMode();

	if (mode == WINDOW_MODE_FULLSCREEN && !this->ApplyFullscreenResolution(width, height))
	{
		// Falha ao trocar o modo de video: mantem o jogo visivel em borderless.
		this->Borderless = true;
		this->WndMode = true;
		mode = this->GetWindowMode();
		width = GetSystemMetrics(SM_CXSCREEN);
		height = GetSystemMetrics(SM_CYSCREEN);
	}
	else if (mode == WINDOW_MODE_WINDOWED)
	{
		ChangeDisplaySettings(NULL, 0);
	}

	const DWORD dwStyle = GetWindowStyleForMode(mode);
	SetWindowLongPtr(hWnd, GWL_STYLE, dwStyle);
	SetWindowLongPtr(hWnd, GWL_EXSTYLE, (mode == WINDOW_MODE_WINDOWED) ? WS_EX_APPWINDOW : 0);

	if (mode == WINDOW_MODE_WINDOWED)
	{
		RECT rc = { 0, 0, (LONG)width, (LONG)height };
		AdjustWindowRect(&rc, dwStyle, FALSE);

		int x = 0;
		int y = 0;
		CenterWindowInWorkArea(hWnd, rc.right - rc.left, rc.bottom - rc.top, x, y);

		SetWindowPos(hWnd, HWND_NOTOPMOST, x, y, rc.right - rc.left, rc.bottom - rc.top,
			SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}
	else
	{
		SetWindowPos(hWnd, HWND_TOP, 0, 0, width, height,
			SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}

	this->InitSize(width, height);
}

void CWINHANDLE::SetDisplayIndex(mu_uint8 index, mu_boolean Fontload)
{
	index = (mu_uint8)res_setting.ClampWindowModeIndex(index);
	wndIndex = index;

	ResolutionConfig* conf = this->LoadCurrentConfig();
	if (conf == NULL)
		return;

	mu_uint32 width = 0;
	mu_uint32 height = 0;
	this->ResolveRenderSize(width, height);

	this->InitSize(width, height);
	this->SetFontSize(conf->fontsize);

	if (Fontload == false && this->GethWnd())
		this->ApplyWindowMode();
}

mu_uint8 CWINHANDLE::GetDisplayIndex()
{
	return wndIndex;
}

mu_uint8 CWINHANDLE::GetDisplayIndex(const std::string text_name)
{
	return res_setting.FindInfoByIndex(text_name);
}

mu_float CWINHANDLE::GetScreenX()
{
	return iWinWidth;
}

mu_float CWINHANDLE::GetScreenY()
{
	return iWinHight;
}

ResolutionConfig* CWINHANDLE::LoadCurrentConfig()
{
	return res_setting.FindInfoByIndex(wndIndex);
}

void CWINHANDLE::Check_State()
{
	if (this->CheckWndMode())
	{
		this->Change_State(IsWindowVisible(hWnd));
	}
}

void CWINHANDLE::Change_State(mu_boolean bActive)
{
	if (this->CheckWndMode() && nid.cbSize != 0)
	{
		WndIconic = bActive;
		Shell_NotifyIcon((bActive ? NIM_ADD : NIM_DELETE), &nid);
		ShowWindow(hWnd, (bActive ? SW_HIDE : SW_SHOW));
	}
}

mu_boolean CWINHANDLE::CheckWndIconic()
{
	return WndIconic && !IsWindowVisible(hWnd);
}

mu_boolean CWINHANDLE::CheckPerformance()
{
	return !this->CheckWndIconic();
}

void CWINHANDLE::SendWindowMessage(const char* format, bool destroyAfter, ...)
{
	va_list args;
	char szMessage[512];
	va_start(args, destroyAfter);
	vsprintf(szMessage, format, args);
	va_end(args);

	g_ErrorReport.Write(szMessage);

	MessageBox(this->GethWnd(), szMessage, NULL, MB_OK);

	if (destroyAfter)
	{
		this->SendPostMessage(WM_DESTROY, 0, 0);
	}
}

void CWINHANDLE::SendNowMessage(UINT Msg, WPARAM wParam, LPARAM lParam)
{
	SendMessage(this->GethWnd(), Msg, wParam, lParam);
}

void CWINHANDLE::SendPostMessage(UINT Msg, WPARAM wParam, LPARAM lParam)
{
	PostMessage(this->GethWnd(), Msg, wParam, lParam);
}

CWINHANDLE* CWINHANDLE::Instance()
{
	static CWINHANDLE s_Instance;
	return &s_Instance;
}

LONG CWINHANDLE::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
#ifdef IMPLEMENT_IMGUI_WIN32
	ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
#endif // IMPLEMENT_IMGUI_WIN32

#ifdef SHUTDOWN_SCALEFORM_INFO
	// A ScaleForm.dll usa OpenGL fixed-function e nao funciona em core
	// profile (renderer moderno).
	if (!gfx::Config::Instance().IsModern() &&
		(SceneFlag == LOG_IN_SCENE || SceneFlag == CHARACTER_SCENE || SceneFlag == MAIN_SCENE))
	{
		gfxinit->CallBack(hwnd, msg, wParam, lParam);
	}
#endif // SHUTDOWN_SCALEFORM_INFO

	switch (msg)
	{
	case WM_SYSKEYDOWN:
	{
		return 0;
	}
	break;
	case WM_SYSCOMMAND:
	{
		if (wParam == SC_KEYMENU || wParam == SC_SCREENSAVE)
		{
			return 0;
		}
	}
	break;
	case WM_KEYDOWN:
		if (wParam == VK_F12)
		{
			gwinhandle->Check_State();
		}
		break;
	case TRAY_ID_MESSAGE:
		if (wParam == TRAY_ID_ICON)
		{
			switch (LOWORD(lParam))
			{
			case WM_LBUTTONDOWN:
				gwinhandle->Change_State(false);
				break;
			case WM_RBUTTONDOWN:
				// Mostrar men� contextual si lo necesitas
				break;
			}
		}
		break;
	case WM_POWERBROADCAST:
		// Ao voltar do repouso, zera a base dos timers para o primeiro
		// frame nao ter delta gigante.
		if (wParam == PBT_APMRESUMEAUTOMATIC)
		{
			gsteady_clock->ResetAfterResume();
		}
		break;
	case WM_ACTIVATE:
		gwinhandle->SetWndActive(LOWORD(wParam) != WA_INACTIVE);

		if (LOWORD(wParam) == WA_INACTIVE)
		{
			if (gwinhandle->CheckWndMode())
			{
				MouseLButton = false;
				MouseLButtonPop = false;
				MouseRButton = false;
				MouseRButtonPop = false;
				MouseRButtonPush = false;
				MouseLButtonDBClick = false;
				MouseMButton = false;
				MouseMButtonPop = false;
				MouseMButtonPush = false;
				MouseWheel = false;
			}
		}
		break;
	case WM_TIMER:
		switch (wParam)
		{
		case HACK_TIMER:
			VM_START;
			CheckHack();
			VM_END;
			break;
		case WINDOWMINIMIZED_TIMER:
			gwinhandle->SendPostMessage(WM_DESTROY, 0, 0);
			break;
		case CHATCONNECT_TIMER:
			g_pFriendMenu->SendChatRoomConnectCheck();
			break;
		case SLIDEHELP_TIMER:
			if (gwinhandle->CheckWndMode())
			{
				if (g_pSlideHelpMgr)
					g_pSlideHelpMgr->CreateSlideText();
			}
			break;
		}
		break;
	case WM_USER_MEMORYHACK:
		KillGLWindow();
		break;
	case WM_NPROTECT_EXIT_TWO:
		SendHackingChecked(0x04, 0);
		SetTimer(gwinhandle->GethWnd(), WINDOWMINIMIZED_TIMER, 1 * 1000, NULL);
		MessageBox(NULL, GlobalText[16], "Error", MB_OK);
		break;
	case WM_ASYNCSELECTMSG:
		switch (WSAGETSELECTEVENT(lParam))
		{
		case FD_CONNECT:
			break;
		case FD_READ:
			SocketClient.nRecv();
			break;
		case FD_WRITE:
			SocketClient.FDWriteSend();
			break;
		case FD_CLOSE:
			g_pChatListBox->AddText("", GlobalText[3], SEASON3B::TYPE_SYSTEM_MESSAGE);
			SocketClient.Close();
			CUIMng::Instance().PopUpMsgWin(MESSAGE_SERVER_LOST);
			break;
		}
		break;
	case WM_CTLCOLOREDIT:
		SetBkColor((HDC)wParam, RGB(0, 0, 0));
		SetTextColor((HDC)wParam, RGB(255, 255, 255));
		return (LRESULT)GetStockObject(BLACK_BRUSH);
		break;
	case WM_ERASEBKGND:
		return TRUE;
		break;
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hDC = BeginPaint(hwnd, &ps);
		EndPaint(hwnd, &ps);
	}
	return 0;
	break;
	case WM_CLOSE:
	case WM_DESTROY:
	{
		Destroy = true;
		SocketClient.Close();
		DestroySound();
		KillGLWindow();
		CloseMainExe();
		GMConnectHex->OpenUpdater();
		PostQuitMessage(0);
	}
	break;
	case WM_SETCURSOR:
		ShowCursor(false);
		break;
	case WM_SIZE:
		if (SIZE_MINIMIZED == wParam)
		{
			if (!gwinhandle->CheckWndMode())
			{
				if (!g_bMinimizedEnabled)
				{
					DWORD dwMess[SIZE_ENCRYPTION_KEY];
					for (int i = 0; i < SIZE_ENCRYPTION_KEY; ++i)
					{
						dwMess[i] = GetTickCount();
					}
					g_SimpleModulusCS.LoadKeyFromBuffer((BYTE*)dwMess, FALSE, FALSE, FALSE, TRUE);
				}
			}
			else
			{
				gwinhandle->Change_State(false);
			}
		}
		break;
	default:
		if (msg >= WM_CHATROOMMSG_BEGIN && msg < WM_CHATROOMMSG_END)
			g_pChatRoomSocketList->ProcessSocketMessage(msg - WM_CHATROOMMSG_BEGIN, WSAGETSELECTEVENT(lParam));
		break;
	}

	MouseLButtonDBClick = false;
	// Usar as coordenadas de render (cliente) como unica fonte: MouseX/Y tambem
	// sao atualizados pelo cursor do Windows no inicio do frame, e comparar as
	// duas fontes cancelava o clique em FPS alto.
	if (MouseLButtonPop == true && (g_iMousePopPosition_x != MouseRenderX || g_iMousePopPosition_y != MouseRenderY))
		MouseLButtonPop = false;
	switch (msg)
	{
	case WM_MOUSEMOVE:
	{
		MouseRenderX = (float)LOWORD(lParam);
		MouseRenderY = (float)HIWORD(lParam);

		if (MouseRenderX < 0)
			MouseRenderX = 0;

		if (MouseRenderX > WindowWidth)
			MouseRenderX = WindowWidth;

		if (MouseRenderY < 0)
			MouseRenderY = 0;

		if (MouseRenderY > WindowHeight)
			MouseRenderY = WindowHeight;

		MouseX = (MouseRenderX / g_fScreenRate_x);
		MouseY = (MouseRenderY / g_fScreenRate_y);
	}
	break;
	case WM_LBUTTONDOWN:
		MouseLButtonPop = false;
		if (!MouseLButton)
			MouseLButtonPush = true;
		MouseLButton = true;
		SetCapture(gwinhandle->GethWnd());
		break;
	case WM_LBUTTONUP:
		MouseLButtonPush = false;
		MouseLButtonPop = true;
		MouseLButton = false;
		g_iMousePopPosition_x = MouseRenderX;
		g_iMousePopPosition_y = MouseRenderY;
		ReleaseCapture();
		break;
	case WM_RBUTTONDOWN:
		MouseRButtonPop = false;
		if (!MouseRButton)
			MouseRButtonPush = true;
		MouseRButton = true;
		SetCapture(gwinhandle->GethWnd());
		break;
	case WM_RBUTTONUP:
		MouseRButtonPush = false;
		if (MouseRButton)
			MouseRButtonPop = true;
		MouseRButton = false;
		ReleaseCapture();
		break;
	case WM_LBUTTONDBLCLK:
		MouseLButtonDBClick = true;
		break;
	case WM_MBUTTONDOWN:
		MouseMButtonPop = false;
		if (!MouseMButton)
			MouseMButtonPush = true;
		MouseMButton = true;
		SetCapture(gwinhandle->GethWnd());
		break;
	case WM_MBUTTONUP:
		MouseMButtonPush = false;
		if (MouseMButton)
			MouseMButtonPop = true;
		MouseRButton = false;
		ReleaseCapture();
		break;
	case WM_MOUSEWHEEL:
	{
		MouseWheel = (short)HIWORD(wParam) / WHEEL_DELTA;
	}
	break;
	case WM_IME_NOTIFY:
		break;
	case WM_CHAR:
	{
		switch (wParam)
		{
		case VK_RETURN:
			SetEnterPressed(true);
			break;
		}
	}
	break;
	}

	if (g_BuffSystem)
	{
		LRESULT result;
		TheBuffStateSystem().HandleWindowMessage(msg, wParam, lParam, result);
	}

	return DefWindowProc(hwnd, msg, wParam, lParam);
}