//*****************************************************************************
// File: UIMng.cpp
//*****************************************************************************

#include "stdafx.h"
#include "gfx/GfxConfig.h"
#include "UIMng.h"
#include "Input.h"
#include "Sprite.h"
#include "GaugeBar.h"
#include "ZzzOpenglUtil.h"
#include "Zzzinfomation.h"
#include "ZzzBMD.h"
#include "ZzzObject.h"
#include "ZzzCharacter.h"
#include "ZzzInterface.h"
#include "GameCensorship.h"
#include "UIControls.h"
#include "ServerListManager.h"
#include "ConnectVersionHex.h"
#include "Winmain.h"
#include "./Utilities/Log/ErrorReport.h"

#define LOAD_DEBUG_MAX_STEPS	32
#define LOAD_DEBUG_SLOW_MS		500
#define LOAD_DEBUG_VERY_SLOW_MS	2000

struct LOAD_DEBUG_STEP
{
	char szName[80];
	DWORD dwMs;
};

static LOAD_DEBUG_STEP s_LoadSteps[LOAD_DEBUG_MAX_STEPS];
static int s_LoadStepCount = 0;
static char s_LoadCurrent[80] = { 0 };
static DWORD s_LoadStepStart = 0;
static DWORD s_LoadStart = 0;
static HDC s_LoadHDC = NULL;
static bool s_LoadActive = false;
static DWORD s_LoadSlowestMs = 0;
static char s_LoadSlowestName[80] = { 0 };

static void LoadDebugCommitCurrent()
{
	if (!s_LoadActive || s_LoadCurrent[0] == 0)
	{
		return;
	}

	DWORD dwMs = timeGetTime() - s_LoadStepStart;
	if (s_LoadStepCount < LOAD_DEBUG_MAX_STEPS)
	{
		strncpy(s_LoadSteps[s_LoadStepCount].szName, s_LoadCurrent, sizeof(s_LoadSteps[s_LoadStepCount].szName) - 1);
		s_LoadSteps[s_LoadStepCount].szName[sizeof(s_LoadSteps[s_LoadStepCount].szName) - 1] = 0;
		s_LoadSteps[s_LoadStepCount].dwMs = dwMs;
		++s_LoadStepCount;
	}

	g_ErrorReport.Write("> Load step [%s] %u ms\r\n", s_LoadCurrent, dwMs);

	if (dwMs >= s_LoadSlowestMs)
	{
		s_LoadSlowestMs = dwMs;
		strncpy(s_LoadSlowestName, s_LoadCurrent, sizeof(s_LoadSlowestName) - 1);
		s_LoadSlowestName[sizeof(s_LoadSlowestName) - 1] = 0;
	}
}

#define	DOCK_EXTENT		10

//#define	UIM_TS_BG_BLACK		0
#define	UIM_TS_BACK0		0
#define	UIM_TS_BACK1		1
#define	UIM_TS_MU			2
#define	UIM_TS_121518		3
#define	UIM_TS_WEBZEN		4
#define UIM_TS_BACK2		5
#define UIM_TS_BACK3		6
#define UIM_TS_BACK4		7
#define UIM_TS_BACK5		8
#define UIM_TS_BACK6		9
#define UIM_TS_BACK7		10
#define UIM_TS_BACK8		11
#define UIM_TS_BACK9		12
#define	UIM_TS_MAX			13

CUIMng::CUIMng()
{
	m_asprTitle = NULL;
	m_pgbLoding = NULL;
	m_pLoadingScene = NULL;

#ifdef MOVIE_DIRECTSHOW
	m_bMoving = false;
#endif // MOVIE_DIRECTSHOW
}

CUIMng::~CUIMng()
{

}

CUIMng& CUIMng::Instance()
{
	static CUIMng s_UIMng;
	return s_UIMng;
}

void CUIMng::CreateTitleSceneUI()
{
	ReleaseTitleSceneUI();

	g_GameCensorship->SetVisible(true);
	g_GameCensorship->SetState(SEASON3A::CGameCensorship::STATE_LOADING);

	CInput& rInput = CInput::Instance();
	float fScaleX = (float)rInput.GetScreenWidth() / 800.0f;
	float fScaleY = (float)rInput.GetScreenHeight() / 600.0f;

	m_asprTitle = new CSprite[UIM_TS_MAX];

	float _fScaleXTemp = (float)rInput.GetScreenWidth() / 1280.0f;
	float _fScaleYTemp = (float)rInput.GetScreenHeight() / 1024.0f;

	m_asprTitle[UIM_TS_BACK0].Create(400, 69, BITMAP_TITLE, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_BACK0].SetPosition(0, 0);

	m_asprTitle[UIM_TS_BACK1].Create(400, 69, BITMAP_TITLE + 1, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_BACK1].SetPosition(400, 0);

	m_asprTitle[UIM_TS_BACK2].Create(400, 100, BITMAP_TITLE + 6, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_BACK2].SetPosition(0, 500);

	m_asprTitle[UIM_TS_BACK3].Create(400, 100, BITMAP_TITLE + 7, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_BACK3].SetPosition(400, 500);

	m_asprTitle[UIM_TS_BACK4].Create(512, 512, BITMAP_TITLE + 8, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK4].SetPosition(0, 119);

	m_asprTitle[UIM_TS_BACK5].Create(512, 512, BITMAP_TITLE + 9, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK5].SetPosition(512, 119);

	m_asprTitle[UIM_TS_BACK6].Create(256, 512, BITMAP_TITLE + 10, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK6].SetPosition(1024, 119);

	m_asprTitle[UIM_TS_BACK7].Create(512, 223, BITMAP_TITLE + 11, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK7].SetPosition(0, 512 + 119);

	m_asprTitle[UIM_TS_BACK8].Create(512, 223, BITMAP_TITLE + 12, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK8].SetPosition(512, 512 + 119);

	m_asprTitle[UIM_TS_BACK9].Create(256, 223, BITMAP_TITLE + 13, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleXTemp, _fScaleYTemp);
	m_asprTitle[UIM_TS_BACK9].SetPosition(1024, 512 + 119);


	m_asprTitle[UIM_TS_MU].Create(216, 138, BITMAP_TITLE + 2, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, _fScaleYTemp, _fScaleYTemp);

	int real_X = ((float)rInput.GetScreenWidth() / _fScaleYTemp);
	int real_Y = (500 * fScaleY) / _fScaleYTemp;
	m_asprTitle[UIM_TS_MU].SetPosition((real_X - 216) / 2, real_Y - 138);

	m_asprTitle[UIM_TS_121518].Create(256, 206, BITMAP_TITLE + 3, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_121518].SetPosition(544, 60);
	m_asprTitle[UIM_TS_WEBZEN].Create(187, 151, BITMAP_TITLE + 4, 0, NULL, 0, 0, false, SPR_SIZING_DATUMS_LT, fScaleX, fScaleY);
	m_asprTitle[UIM_TS_WEBZEN].SetPosition(307, 225);

	m_pgbLoding = new CGaugeBar;

	RECT rc = { 0, 0, 656, 15 };
	m_pgbLoding->Create(4, 15, BITMAP_TITLE + 5, &rc, 0, 0, -1, true, fScaleX, fScaleY);

	m_pgbLoding->SetPosition(72, 540);

	for (int i = 0; i < UIM_TS_MAX; ++i)
	{
		m_asprTitle[i].Show();
	}
	m_pgbLoding->Show();
	m_asprTitle[UIM_TS_121518].Show(false);
	m_nScene = UIM_SCENE_TITLE;
}

void CUIMng::ReleaseTitleSceneUI()
{
	g_GameCensorship->SetVisible(false);

	SAFE_DELETE_ARRAY(m_asprTitle);
	SAFE_DELETE(m_pgbLoding);

	m_nScene = UIM_SCENE_NONE;
}

void CUIMng::BeginLoadProgress(HDC hDC)
{
	s_LoadHDC = hDC;
	s_LoadStart = timeGetTime();
	s_LoadStepStart = s_LoadStart;
	s_LoadStepCount = 0;
	s_LoadCurrent[0] = 0;
	s_LoadSlowestMs = 0;
	s_LoadSlowestName[0] = 0;
	s_LoadActive = true;
	ZeroMemory(s_LoadSteps, sizeof(s_LoadSteps));
	g_ErrorReport.Write("> Load progress start\r\n");
}

void CUIMng::SetLoadProgress(HDC hDC, DWORD dwNow, DWORD dwTotal, const char* pszStep)
{
	if (hDC == NULL)
	{
		hDC = (s_LoadHDC != NULL) ? s_LoadHDC : g_hDC;
	}

	LoadDebugCommitCurrent();

	s_LoadHDC = hDC;
	if (pszStep != NULL)
	{
		strncpy(s_LoadCurrent, pszStep, sizeof(s_LoadCurrent) - 1);
		s_LoadCurrent[sizeof(s_LoadCurrent) - 1] = 0;
	}
	else
	{
		s_LoadCurrent[0] = 0;
	}
	s_LoadStepStart = timeGetTime();
	s_LoadActive = true;

	RenderTitleSceneUI(hDC, dwNow, dwTotal, pszStep);
}

void CUIMng::FinishLoadProgress()
{
	LoadDebugCommitCurrent();
	s_LoadCurrent[0] = 0;

	DWORD dwTotalMs = timeGetTime() - s_LoadStart;
	g_ErrorReport.Write("> Load progress done in %u ms (slowest: %s %u ms)\r\n",
		dwTotalMs, s_LoadSlowestName[0] ? s_LoadSlowestName : "-", s_LoadSlowestMs);

	s_LoadActive = false;
}

void CUIMng::RenderTitleSceneUI(HDC hDC, DWORD dwNow, DWORD dwTotal, const char* pszStatus)
{
	MSG msg;
	while (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT)
		{
			::PostQuitMessage((int)msg.wParam);
			return;
		}

		// Durante o carregamento nao ha jogo para receber entrada: despacha
		// apenas mensagens de janela/temporizador e as mensagens personalizadas
		// (socket/launcher). Evita reentrancia de UI e cliques perdidos.
		if (msg.message == WM_SIZE
			|| msg.message == WM_TIMER
			|| msg.message >= WM_USER)
		{
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
	}

	if (m_asprTitle == NULL || m_pgbLoding == NULL)
	{
		return;
	}

	::BeginOpengl();
	::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	::BeginBitmap();

	for (int i = 0; i < UIM_TS_MAX; ++i)
	{
		if (i == 2)
		{
			continue;
		}
		m_asprTitle[i].Render();
	}

	m_asprTitle[UIM_TS_MU].Render();
	m_pgbLoding->SetValue(dwNow, dwTotal);
	m_pgbLoding->Render();

	// O painel de debug do carregamento aparece por padrao em builds Debug.
	// Em Release so aparece com Graphics.ini -> Verbose=1.
	// Os tempos continuam sendo gravados no log (g_ErrorReport).
#if defined(DEBUG) && !defined(NDEBUG)
	const bool bShowLoadDebug = true;
#else
	const bool bShowLoadDebug = gfx::Config::Instance().GetVerbose();
#endif
	if (g_pRenderText != NULL && bShowLoadDebug)
	{
		char szLine[160];
		// Coordenadas de referencia 800x600, escaladas como a arte do loading.
		CInput& rLoadInput = CInput::Instance();
		const float fScaleX = static_cast<float>(rLoadInput.GetScreenWidth()) / 800.0f;
		const float fScaleY = static_cast<float>(rLoadInput.GetScreenHeight()) / 600.0f;
		const char* pszStep = (pszStatus && pszStatus[0]) ? pszStatus : s_LoadCurrent;
		DWORD dwNowMs = s_LoadActive ? (timeGetTime() - s_LoadStepStart) : 0;
		DWORD dwTotalMs = (s_LoadStart != 0) ? (timeGetTime() - s_LoadStart) : 0;
		DWORD dwPercent = 0;
		if (dwTotal > 0)
		{
			dwPercent = (dwNow * 100) / dwTotal;
			if (dwPercent > 100)
			{
				dwPercent = 100;
			}
		}

		EnableAlphaTest();
		g_pRenderText->SetFont(g_hFont);
		g_pRenderText->SetBgColor(0, 0, 0, 160);

		g_pRenderText->SetTextColor(255, 255, 80, 255);
		sprintf(szLine, "Carregando recursos  %u%%  (%u / %u)", dwPercent, dwNow, dwTotal);
		g_pRenderText->RenderText((int)(20.f * fScaleX), (int)(78.f * fScaleY), szLine, 0, 0, RT3_SORT_LEFT);

		g_pRenderText->SetTextColor(255, 255, 255, 255);
		sprintf(szLine, "Etapa atual: %s", (pszStep && pszStep[0]) ? pszStep : "...");
		g_pRenderText->RenderText((int)(20.f * fScaleX), (int)(94.f * fScaleY), szLine, 0, 0, RT3_SORT_LEFT);

		if (dwNowMs >= LOAD_DEBUG_VERY_SLOW_MS)
		{
			g_pRenderText->SetTextColor(255, 80, 80, 255);
		}
		else if (dwNowMs >= LOAD_DEBUG_SLOW_MS)
		{
			g_pRenderText->SetTextColor(255, 200, 60, 255);
		}
		sprintf(szLine, "Tempo desta etapa: %u ms   |   Total: %.1f s", dwNowMs, dwTotalMs / 1000.0f);
		g_pRenderText->RenderText((int)(20.f * fScaleX), (int)(110.f * fScaleY), szLine, 0, 0, RT3_SORT_LEFT);

		int nY = (int)(130.f * fScaleY);
		int nStart = 0;
		if (s_LoadStepCount > 14)
		{
			nStart = s_LoadStepCount - 14;
		}

		g_pRenderText->SetTextColor(180, 220, 255, 255);
		g_pRenderText->RenderText((int)(20.f * fScaleX), nY, "Historico (amarelo > 0.5s, vermelho > 2s):", 0, 0, RT3_SORT_LEFT);
		nY += (int)(16.f * fScaleY);

		for (int i = nStart; i < s_LoadStepCount; ++i)
		{
			if (s_LoadSteps[i].dwMs >= LOAD_DEBUG_VERY_SLOW_MS)
			{
				g_pRenderText->SetTextColor(255, 90, 90, 255);
			}
			else if (s_LoadSteps[i].dwMs >= LOAD_DEBUG_SLOW_MS)
			{
				g_pRenderText->SetTextColor(255, 210, 70, 255);
			}
			else
			{
				g_pRenderText->SetTextColor(200, 200, 200, 255);
			}

			sprintf(szLine, "%2d. %-28s  %6u ms", i + 1, s_LoadSteps[i].szName, s_LoadSteps[i].dwMs);
			g_pRenderText->RenderText((int)(20.f * fScaleX), nY, szLine, 0, 0, RT3_SORT_LEFT);
			nY += (int)(14.f * fScaleY);
		}

		if (s_LoadSlowestName[0])
		{
			g_pRenderText->SetTextColor(255, 160, 80, 255);
			sprintf(szLine, "Mais lenta ate agora: %s  (%u ms)", s_LoadSlowestName, s_LoadSlowestMs);
			g_pRenderText->RenderText((int)(20.f * fScaleX), (int)(508.f * fScaleY), szLine, 0, 0, RT3_SORT_LEFT);
		}

		g_pRenderText->SetBgColor(0, 0, 0, 0);
	}

	GMConnectHex->data_end();

	::EndBitmap();
	::EndOpengl();
	::glFlush();
	::SwapBuffers(hDC);
}

void CUIMng::Create()
{
	m_bCursorOnUI = false;
	m_bBlockCharMove = false;
	m_bWinActive = false;
	m_nScene = UIM_SCENE_NONE;

	return;
}

void CUIMng::RemoveWinList()
{
	CWin* pWin;
	while (m_WinList.GetCount())
	{
		pWin = (CWin*)m_WinList.RemoveHead();
		pWin->Release();
	}
}

void CUIMng::Release()
{
	RemoveWinList();

	m_CharInfoBalloonMng.Release();

	m_nScene = UIM_SCENE_NONE;
}

void CUIMng::CreateLoginScene()
{
	g_GameCensorship->SetVisible(false);

	RemoveWinList();

	m_CharInfoBalloonMng.Release();

	CInput& rInput = CInput::Instance();

	m_MsgWin.Create();
	m_WinList.AddHead(&m_MsgWin);
	m_MsgWin.SetPosition((rInput.GetScreenWidth() - 352) / 2,
		(rInput.GetScreenHeight() - 113) / 2);

	m_SysMenuWin.Create();
	m_WinList.AddHead(&m_SysMenuWin);

	m_OptionWin.Create();
	m_WinList.AddHead(&m_OptionWin);

	m_LoginMainWin.Create();
	m_WinList.AddHead(&m_LoginMainWin);

	int nBaseY = int(567.0f / 600.0f * (float)rInput.GetScreenHeight());
	m_LoginMainWin.SetPosition(30, nBaseY - m_LoginMainWin.GetHeight() - 11);

	m_ServerSelWin.Create();
	m_WinList.AddHead(&m_ServerSelWin);
	m_ServerSelWin.SetPosition(
		(rInput.GetScreenWidth() - m_ServerSelWin.GetWidth()) / 2,
		(rInput.GetScreenHeight() - m_ServerSelWin.GetHeight()) / 2);

	m_LoginWin.Create();
	m_WinList.AddHead(&m_LoginWin);
	m_LoginWin.SetPosition(
		(rInput.GetScreenWidth() - m_LoginWin.GetWidth()) / 2,
		(rInput.GetScreenHeight() - m_LoginWin.GetHeight()) * 2 / 3);

	m_CreditWin.Create();
	m_WinList.AddHead(&m_CreditWin);

	m_bSysMenuWinShow = false;
	m_nScene = UIM_SCENE_LOGIN;
}

void CUIMng::CreateCharacterScene()
{
	g_GameCensorship->SetState(g_ServerListManager->GetCensorshipIndex());

	RemoveWinList();

	m_CharInfoBalloonMng.Create();

	CInput& rInput = CInput::Instance();

	m_MsgWin.Create();
	m_WinList.AddHead(&m_MsgWin);
	m_MsgWin.SetPosition((rInput.GetScreenWidth() - 352) / 2,
		(rInput.GetScreenHeight() - 113) / 2);

	m_ServerMsgWin.Create();
	m_WinList.AddHead(&m_ServerMsgWin);
	int nBaseY = int(31.0f / 600.0f * (float)rInput.GetScreenHeight());
	m_ServerMsgWin.SetPosition(10, nBaseY + 10);

	m_SysMenuWin.Create();
	m_WinList.AddHead(&m_SysMenuWin);

	m_OptionWin.Create();
	m_WinList.AddHead(&m_OptionWin);

	m_CharSelMainWin.Create();
	m_WinList.AddHead(&m_CharSelMainWin);
	nBaseY = int(567.0f / 600.0f * (float)rInput.GetScreenHeight());
	m_CharSelMainWin.SetPosition(22, nBaseY - m_CharSelMainWin.GetHeight() - 11);

	m_CharMakeWin.Create();
	m_WinList.AddHead(&m_CharMakeWin);

	m_CharMakeWin.SetPosition((rInput.GetScreenWidth() - 454) / 2, (rInput.GetScreenHeight() - 406) / 2);

	m_CharSelMainWin.UpdateDisplay();
	m_CharInfoBalloonMng.UpdateDisplay();

	ShowWin(&m_CharSelMainWin);

	m_bSysMenuWinShow = false;
	m_nScene = UIM_SCENE_CHARACTER;
}

void CUIMng::CreateMainScene()
{
	RemoveWinList();

	m_CharInfoBalloonMng.Release();

	m_nScene = UIM_SCENE_MAIN;
}

CWin* CUIMng::SetActiveWin(CWin* pWin)
{
	CWin* pBeforeActWin = (CWin*)m_WinList.GetHead();

	if (pBeforeActWin == NULL)
		return NULL;

	if (pBeforeActWin->IsActive())
		pBeforeActWin->Active(FALSE);
	else
		pBeforeActWin = NULL;

	if (pWin->IsShow())
	{
		if (!m_WinList.RemoveAt(m_WinList.Find(pWin)))
			return NULL;

		m_bWinActive = true;
		m_WinList.AddHead(pWin);
	}

	return pBeforeActWin;
}

void CUIMng::ShowWin(CWin* pWin)
{
	pWin->Show(TRUE);
	SetActiveWin(pWin);
}

void CUIMng::HideWin(CWin* pWin)
{
	if (!m_WinList.RemoveAt(m_WinList.Find(pWin)))
		return;

	pWin->Show(FALSE);
	pWin->Active(FALSE);
	m_WinList.AddTail(pWin);

	pWin = (CWin*)m_WinList.GetHead();
	if (pWin->IsShow())
		m_bWinActive = true;
}

void CUIMng::CheckDockWin()
{
	NODE* position = m_WinList.GetHeadPosition();
	if (NULL == position)
		return;

	CWin* pMovWin = (CWin*)m_WinList.GetNext(position);

	if (pMovWin->GetState() != WS_MOVE)
		return;

	pMovWin->SetDocking(false);

	RECT rcMovWin = { pMovWin->GetTempXPos(), pMovWin->GetTempYPos(),
		pMovWin->GetTempXPos() + pMovWin->GetWidth(),
		pMovWin->GetTempYPos() + pMovWin->GetHeight() };

	RECT rcDock[4] =
	{
		{ rcMovWin.left - DOCK_EXTENT, rcMovWin.top - DOCK_EXTENT,
			rcMovWin.left + DOCK_EXTENT, rcMovWin.top + DOCK_EXTENT },
		{ rcMovWin.right - DOCK_EXTENT, rcMovWin.top - DOCK_EXTENT,
			rcMovWin.right + DOCK_EXTENT, rcMovWin.top + DOCK_EXTENT },
		{ rcMovWin.left - DOCK_EXTENT, rcMovWin.bottom - DOCK_EXTENT,
			rcMovWin.left + DOCK_EXTENT, rcMovWin.bottom + DOCK_EXTENT },
		{ rcMovWin.right - DOCK_EXTENT, rcMovWin.bottom - DOCK_EXTENT,
			rcMovWin.right + DOCK_EXTENT, rcMovWin.bottom + DOCK_EXTENT }
	};

	CInput& rInput = CInput::Instance();

	POINT pt[4] = { { 0, 0 }, { rInput.GetScreenWidth(), 0 },
		{ 0, rInput.GetScreenHeight() },
		{ rInput.GetScreenWidth(), rInput.GetScreenHeight() } };

	if (::PtInRect(&rcDock[0], pt[0]))
	{
		pMovWin->SetPosition(pt[0].x, pt[0].y);
		pMovWin->SetDocking(true);
	}
	else if (::PtInRect(&rcDock[1], pt[1]))
	{
		pMovWin->SetPosition(pt[1].x - pMovWin->GetWidth(), pt[1].y);
		pMovWin->SetDocking(true);
	}
	else if (::PtInRect(&rcDock[2], pt[2]))
	{
		pMovWin->SetPosition(pt[2].x, pt[2].y - pMovWin->GetHeight());
		pMovWin->SetDocking(true);
	}
	else if (::PtInRect(&rcDock[3], pt[3]))
	{
		pMovWin->SetPosition(pt[3].x - pMovWin->GetWidth(),
			pt[3].y - pMovWin->GetHeight());
		pMovWin->SetDocking(true);
	}
	else if (rcDock[0].top < 0 && rcDock[0].bottom > 0)
	{
		pMovWin->SetPosition(rcMovWin.left, 0);
		pMovWin->SetDocking(true);
	}
	else if (rcDock[2].top < pt[2].y && rcDock[2].bottom > pt[2].y)
	{
		pMovWin->SetPosition(rcMovWin.left, pt[2].y - pMovWin->GetHeight());
		pMovWin->SetDocking(true);
	}
	else if (rcDock[0].left < 0 && rcDock[0].right > 0)
	{
		pMovWin->SetPosition(0, rcMovWin.top);
		pMovWin->SetDocking(true);
	}
	else if (rcDock[1].left < pt[1].x && rcDock[1].right > pt[1].x)
	{
		pMovWin->SetPosition(pt[1].x - pMovWin->GetWidth(), rcMovWin.top);
		pMovWin->SetDocking(true);
	}

	BOOL bEdgeDocking = FALSE;
	int i, j, nXCoord, nYCoord;
	CWin* pWin;

	while (position)
	{
		pWin = (CWin*)m_WinList.GetNext(position);
		if (!pWin->IsShow())
			continue;

		pt[0].x = pWin->GetXPos();
		pt[0].y = pWin->GetYPos();
		pt[1].x = pWin->GetXPos() + pWin->GetWidth();
		pt[1].y = pt[0].y;
		pt[2].x = pt[0].x;
		pt[2].y = pWin->GetYPos() + pWin->GetHeight();
		pt[3].x = pt[1].x;
		pt[3].y = pt[2].y;

		for (i = 0; i < 4; i++)
		{
			for (j = 0; j < 4; j++)
			{
				if (i != j && ::PtInRect(&rcDock[i], pt[j]))
				{
					bEdgeDocking = TRUE;
					goto DOCKING;
				}
			}
		}

		if (pt[0].x < rcDock[1].left && pt[1].x > rcDock[0].right)
		{
			nXCoord = rcMovWin.left;
			if (pt[2].y > rcDock[0].top && pt[2].y < rcDock[0].bottom)
			{
				if (SetDockWinPosition(pMovWin, nXCoord, pt[2].y))
					continue;
			}
			else if (pt[0].y > rcDock[2].top && pt[0].y < rcDock[2].bottom)
			{
				if (SetDockWinPosition(pMovWin,
					nXCoord, pt[0].y - pMovWin->GetHeight()))
					continue;
			}
		}
		else if (pt[0].y < rcDock[2].top && pt[2].y > rcDock[0].bottom)
		{
			nYCoord = rcMovWin.top;
			if (pt[1].x > rcDock[0].left && pt[1].x < rcDock[0].right)
			{
				if (SetDockWinPosition(pMovWin, pt[1].x, nYCoord))
					continue;
			}
			else if (pt[0].x > rcDock[1].left && pt[0].x < rcDock[1].right)
			{
				if (SetDockWinPosition(pMovWin,
					pt[0].x - pMovWin->GetWidth(), nYCoord))
					continue;
			}
		}
	}

DOCKING:
	if (bEdgeDocking)
	{
		switch (j)
		{
		case 0:
			switch (i)
			{
			case 1:
				nXCoord = pWin->GetXPos() - pMovWin->GetWidth();
				nYCoord = pWin->GetYPos();
				break;
			case 2:
				nXCoord = pWin->GetXPos();
				nYCoord = pWin->GetYPos() - pMovWin->GetHeight();
				break;
			case 3:
				nXCoord = pWin->GetXPos() - pMovWin->GetWidth();
				nYCoord = pWin->GetYPos() - pMovWin->GetHeight();
			}
			break;

		case 1:
			switch (i)
			{
			case 0:
				nXCoord = pWin->GetXPos() + pWin->GetWidth();
				nYCoord = pWin->GetYPos();
				break;
			case 2:
				nXCoord = pWin->GetXPos() + pWin->GetWidth();
				nYCoord = pWin->GetYPos() - pMovWin->GetHeight();
				break;
			case 3:
				nXCoord = pWin->GetXPos() + pWin->GetWidth()
					- pMovWin->GetWidth();
				nYCoord = pWin->GetYPos() - pMovWin->GetHeight();
			}
			break;

		case 2:
			switch (i)
			{
			case 0:
				nXCoord = pWin->GetXPos();
				nYCoord = pWin->GetYPos() + pWin->GetHeight();
				break;
			case 1:
				nXCoord = pWin->GetXPos() - pMovWin->GetWidth();
				nYCoord = pWin->GetYPos() + pWin->GetHeight();
				break;
			case 3:
				nXCoord = pWin->GetXPos() - pMovWin->GetWidth();
				nYCoord = pWin->GetYPos() + pWin->GetHeight()
					- pMovWin->GetHeight();
			}
			break;

		case 3:
			switch (i)
			{
			case 0:
				nXCoord = pWin->GetXPos() + pWin->GetWidth();
				nYCoord = pWin->GetYPos() + pWin->GetHeight();
				break;
			case 1:
				nXCoord = pWin->GetXPos() + pWin->GetWidth()
					- pMovWin->GetWidth();
				nYCoord = pWin->GetYPos() + pWin->GetHeight();
				break;
			case 2:
				nXCoord = pWin->GetXPos() + pWin->GetWidth();
				nYCoord = pWin->GetYPos() + pWin->GetHeight()
					- pMovWin->GetHeight();
			}
		}
		SetDockWinPosition(pMovWin, nXCoord, nYCoord);
	}
}

bool CUIMng::SetDockWinPosition(CWin* pMoveWin, int nDockX, int nDockY)
{
	CInput& rInput = CInput::Instance();
	RECT rcDummy;
	RECT rcScreen = { 0, 0, rInput.GetScreenWidth(), rInput.GetScreenHeight() };
	RECT rcMoveWin = { nDockX, nDockY,
		nDockX + pMoveWin->GetWidth(), nDockY + pMoveWin->GetHeight() };

	if (::IntersectRect(&rcDummy, &rcScreen, &rcMoveWin))
	{
		pMoveWin->SetPosition(nDockX, nDockY);
		pMoveWin->SetDocking(true);
		return true;
	}

	return false;
}

void CUIMng::Update(double dDeltaTick)
{
	if (UIM_SCENE_NONE == m_nScene || m_WinList.IsEmpty())
		return;

	if (m_bWinActive)
	{
		CWin* pWin = (CWin*)m_WinList.GetHead();
		if (pWin->IsShow())
		{
			pWin->Active(true);
			m_bWinActive = false;
		}
	}

	CInput& rInput = CInput::Instance();
	if (rInput.IsKeyDown(VK_ESCAPE))
	{
		m_bSysMenuWinShow = !m_bSysMenuWinShow;
	}

	CWin* pWin;
	NODE* position;

	m_bCursorOnUI = false;

	if (rInput.IsLBtnDn())
	{
		bool bWinClick = false;
		position = m_WinList.GetHeadPosition();
		while (position)
		{
			pWin = (CWin*)m_WinList.GetNext(position);

			if (pWin->CursorInWin(WA_ALL))
			{
				SetActiveWin(pWin);
				bWinClick = true;
				break;
			}
		}

		if (!bWinClick)
		{
			pWin = (CWin*)m_WinList.GetHead();
			pWin->Active(false);
		}
	}
	else if (rInput.IsLBtnUp())
	{
		m_bBlockCharMove = false;
	}
	int nlist = m_WinList.GetCount();
	CWin** apTempWin = new (CWin * [nlist]);

	position = m_WinList.GetHeadPosition();
	for (int i = 0; i < nlist; ++i)
	{
		apTempWin[i] = (CWin*)m_WinList.GetNext(position);
		apTempWin[i]->ActiveBtns(false);
	}

	position = m_WinList.GetHeadPosition();
	while (position)
	{
		pWin = (CWin*)m_WinList.GetNext(position);
		if (pWin->CursorInWin(WA_ALL))
		{
			pWin->ActiveBtns(true);
			break;
		}
	}

	for (int i = 0; i < nlist; ++i)
	{
		apTempWin[i]->Update(dDeltaTick);
	}

	SAFE_DELETE_ARRAY(apTempWin);

	CheckDockWin();

	position = m_WinList.GetHeadPosition();
	while (position)
	{
		pWin = (CWin*)m_WinList.GetNext(position);

		switch (pWin->GetState())
		{
		case WS_ETC:
			m_bCursorOnUI = true;
			break;
		case WS_MOVE:
			m_bCursorOnUI = true;
			break;
		case WS_EXTEND_UP:
			m_bCursorOnUI = true;
			break;
		case WS_EXTEND_DN:
			m_bCursorOnUI = true;
			break;
		}

		if (m_bCursorOnUI)
			break;

		if (pWin->CursorInWin(WA_ALL))
		{
			m_bCursorOnUI = true;
			break;
		}
	}
}

void CUIMng::Render()
{
	if (UIM_SCENE_NONE == m_nScene)
		return;

	m_CharInfoBalloonMng.Render();

	CWin* pWin;
	NODE* position = m_WinList.GetTailPosition();
	while (position)
	{
		pWin = (CWin*)m_WinList.GetPrev(position);
		pWin->Render();
	}
}

void CUIMng::PopUpMsgWin(int nMsgCode, char* pszMsg)
{
	if (UIM_SCENE_NONE == m_nScene || UIM_SCENE_TITLE == m_nScene || UIM_SCENE_LOADING == m_nScene)
		return;

	if (UIM_SCENE_MAIN == m_nScene)
		return;

	m_MsgWin.PopUp(nMsgCode, pszMsg);
}

void CUIMng::AddServerMsg(char* pszMsg)
{
	if (UIM_SCENE_CHARACTER != m_nScene)
		return;

	m_ServerMsgWin.AddMsg(pszMsg);
}


bool CUIMng::IsInterfaceLogin()
{
	if (!(m_MsgWin.IsShow() || m_LoginWin.IsShow() || m_SysMenuWin.IsShow() || m_OptionWin.IsShow() || m_CreditWin.IsShow()) && m_LoginMainWin.IsShow() && m_ServerSelWin.IsShow() && IsSysMenuWinShow())
	{
		return true;
	}
	return false;
}

bool CUIMng::IsInterfaceCharacter()
{
	if (m_MsgWin.IsShow() || m_CharMakeWin.IsShow() || m_SysMenuWin.IsShow() || m_OptionWin.IsShow())
	{
		return true;
	}
	return false;
}
