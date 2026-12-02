//////////////////////////////////////////////////////////////////////
// NewUIMoveCommandWindow.cpp: implementation of the CNewUIMoveCommandWindow class.
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "NewUIMoveCommandWindow.h"
#include "NewUISystem.h"
#include "ZzzInterface.h"
#include "wsclientinline.h"
#include "ChangeRingManager.h"
#include "KeyGenerater.h"
#include "Local.h"
#include "ServerListManager.h"
#include "ZzzOpenData.h"
#include "MapManager.h"
#include "CharacterManager.h"

using namespace SEASON3B;

namespace
{
	DWORD s_dwLastMoveCheckTick = 0;

	const int MapNameCount = 6;

	const std::string MapName[MapNameCount] =
	{
		"Lorencia",
		"Noria",
		"Elbeland",
		"Dungeon",
		"Devias",
		"LostTower",
	};

	const bool IsLuckySeal(const std::string& name)
	{
		if (name.size() != 0)
		{
			for (int i = 0; i < MapNameCount; ++i)
			{
				if (name == MapName[i])
				{
					return true;
				}
			}
		}
		return false;
	}
};

CNewUIMoveCommandWindow::CNewUIMoveCommandWindow()
{
	m_pNewUIMng = NULL;
	m_Pos.x = m_Pos.y = 0;

	memset(&m_StartUISubjectName, 0, sizeof(POINT));
	memset(&m_StartMapNamePos, 0, sizeof(POINT));
	memset(&m_MapNameUISize, 0, sizeof(POINT));
	memset(&m_StrifePos, 0, sizeof(POINT));
	memset(&m_MapNamePos, 0, sizeof(POINT));
	memset(&m_ReqLevelPos, 0, sizeof(POINT));
	memset(&m_ReqZenPos, 0, sizeof(POINT));
	memset(&m_ScrollBarPos, 0, sizeof(POINT));
	memset(&m_ScrollBtnStartPos, 0, sizeof(POINT));
	memset(&m_ScrollBtnPos, 0, sizeof(POINT));
	m_iScrollBarHeightPixel = 0;
	m_iRenderStartTextIndex = 0;
	m_iNumPage = 0;
	m_iMousePosY = 0;
	m_bScrollBtnActive = false;
	m_iScrollBtnMouseEvent = MOVECOMMAND_MOUSEBTN_NORMAL;
}

CNewUIMoveCommandWindow::~CNewUIMoveCommandWindow()
{
	Release();
}

bool SEASON3B::CNewUIMoveCommandWindow::Create(CNewUIManager* pNewUIMng, int x, int y)
{
	if (NULL == pNewUIMng)
		return false;

	m_pNewUIMng = pNewUIMng;
	m_pNewUIMng->AddUIObj(SEASON3B::INTERFACE_MOVEMAP, this);

	SetPos(x, y);

	LoadImages();

	Show(false);

	return true;
}

void SEASON3B::CNewUIMoveCommandWindow::Release()
{
	UnloadImages();

	if (m_pNewUIMng)
	{
		m_pNewUIMng->RemoveUIObj(this);
		m_pNewUIMng = NULL;
	}
}

void SEASON3B::CNewUIMoveCommandWindow::SetPos(int x, int y)
{
	m_Pos.x = x;
	m_Pos.y = y;

	m_MapNameUISize.x = MOVE_FRAME_WIDTH;
	m_MapNameUISize.y = MOVE_FRAME_HEIGHT;

	m_listMoveInfoData = CMoveCommandData::GetInstance()->GetMoveCommandDatalist();

	// 8 linhas x 14px = 112px (de y+47 ate y+159, encerrando logo acima de MOVE_INNER_BOTTOM = 165).
	m_iRealFontHeight = 14;

	m_StartUISubjectName.x = m_Pos.x + 12;
	m_StartUISubjectName.y = m_Pos.y + 10;

	m_StrifePos.x = m_Pos.x + MOVE_COL_STATUS_X;
	m_MapNamePos.x = m_Pos.x + MOVE_COL_MAP_X;
	m_ReqLevelPos.x = m_Pos.x + MOVE_COL_LEVEL_X;
	m_ReqZenPos.x = m_Pos.x + MOVE_COL_ZEN_X;

	m_StartMapNamePos.x = m_Pos.x + 10;
	m_StartMapNamePos.y = m_Pos.y + 47;

	m_StrifePos.y = m_Pos.y + 32;
	m_MapNamePos.y = m_Pos.y + 32;
	m_ReqLevelPos.y = m_Pos.y + 32;
	m_ReqZenPos.y = m_Pos.y + 32;

	// Barra de rolagem posicionada na coluna dedicada a direita (x + 313), sem sobrepor a lista.
	m_ScrollBarPos.x = m_Pos.x + MOVE_FRAME_WIDTH - 17;
	m_ScrollBarPos.y = m_Pos.y + 46;

	m_ScrollBtnStartPos.x = m_ScrollBarPos.x - (MOVECOMMAND_SCROLLBTN_WIDTH / 2 - MOVECOMMAND_SCROLLBAR_TOP_WIDTH / 2);
	m_ScrollBtnStartPos.y = m_ScrollBarPos.y;
	m_ScrollBtnPos.x = m_ScrollBtnStartPos.x;
	m_ScrollBtnPos.y = m_ScrollBtnStartPos.y;

	m_iScrollBarHeightPixel = (MOVECOMMAND_MAX_RENDER_TEXTLINE * m_iRealFontHeight) + 1;

	// ----- rolagem -----
	const int nItems = (int)m_listMoveInfoData.size();
	const int nSteps = nItems - MOVECOMMAND_MAX_RENDER_TEXTLINE;

	m_iNumPage = (nItems + MOVECOMMAND_MAX_RENDER_TEXTLINE - 1) / MOVECOMMAND_MAX_RENDER_TEXTLINE;

	m_iTotalMoveScrBtnperStep = (nSteps > 0) ? nSteps : 0;
	m_iRemainMoveScrBtnperStep = m_iTotalMoveScrBtnperStep;
	m_iTotalMoveScrBtnPixel = m_iScrollBarHeightPixel - MOVECOMMAND_SCROLLBTN_HEIGHT;
	m_iRemainMoveScrBtnPixel = m_iTotalMoveScrBtnPixel;
	m_iAcumMoveMouseScrollPixel = 0;
	m_bScrollBtnActive = (m_iTotalMoveScrBtnperStep > 0);

	if (m_iTotalMoveScrBtnperStep > 0)
	{
		m_iMinMoveScrBtnPixelperStep = m_iTotalMoveScrBtnPixel / m_iTotalMoveScrBtnperStep;
		m_iMaxMoveScrBtnPixelperStep = m_iMinMoveScrBtnPixelperStep + 1;
		const int iTotalNumMax = m_iTotalMoveScrBtnPixel - (m_iTotalMoveScrBtnperStep * m_iMinMoveScrBtnPixelperStep);
		m_iTotalNumMinMoveScrBtnperStep = m_iTotalMoveScrBtnperStep - iTotalNumMax;
	}
	else
	{
		m_iMinMoveScrBtnPixelperStep = 0;
		m_iMaxMoveScrBtnPixelperStep = 0;
		m_iTotalNumMinMoveScrBtnperStep = 0;
	}
	m_icurMoveScrBtnPixelperStep = m_iMaxMoveScrBtnPixelperStep;

	m_iRenderStartTextIndex = 0;
	m_iRenderEndTextIndex = (nItems < MOVECOMMAND_MAX_RENDER_TEXTLINE) ? nItems : MOVECOMMAND_MAX_RENDER_TEXTLINE;
}

bool SEASON3B::CNewUIMoveCommandWindow::IsLuckySealBuff()
{
	if (g_isCharacterBuff((&Hero->Object), eBuff_Seal1)
		|| g_isCharacterBuff((&Hero->Object), eBuff_Seal2)
		|| g_isCharacterBuff((&Hero->Object), eBuff_Seal3)
		|| g_isCharacterBuff((&Hero->Object), eBuff_Seal4)
		|| g_isCharacterBuff((&Hero->Object), eBuff_Seal_HpRecovery)
		|| g_isCharacterBuff((&Hero->Object), eBuff_Seal_MpRecovery)
		|| g_isCharacterBuff((&Hero->Object), eBuff_AscensionSealMaster)
		|| g_isCharacterBuff((&Hero->Object), eBuff_WealthSealMaster)
		|| g_isCharacterBuff((&Hero->Object), eBuff_NewWealthSeal)
		|| g_isCharacterBuff((&Hero->Object), eBuff_PartyExpBonus)
		)
	{
		return true;
	}
	return false;
}

bool SEASON3B::CNewUIMoveCommandWindow::IsMapMove(const std::string& src)
{
	if (Hero->Object.Kind == KIND_PLAYER
		&& Hero->Object.Type == MODEL_PLAYER
		&& Hero->Object.SubType == MODEL_GM_CHARACTER)
	{
		return true;
	}

	if (g_isCharacterBuff((&Hero->Object), eBuff_GMEffect))
	{
		return true;
	}

	if (IsLuckySealBuff() == false) {
		char lpszStr1[1024]; char* lpszStr2 = NULL;
		if (src.find(GlobalText[260]) != std::string::npos)
		{
			std::string temp = GlobalText[260];
			temp += ' ';
			strncpy(lpszStr1, src.c_str(), sizeof(lpszStr1) - 1);
			lpszStr1[sizeof(lpszStr1) - 1] = '\0';
			lpszStr2 = strtok(lpszStr1, temp.c_str());
			if (lpszStr2 == NULL) return false;

			SettingCanMoveMap();
			std::list<CMoveCommandData::MOVEINFODATA*>::iterator li = m_listMoveInfoData.begin();
			for (; li != m_listMoveInfoData.end(); ++li)
			{
				(*li)->_bCanMove = false;
				if (!strcmp(lpszStr2, (*li)->_ReqInfo.szMainMapName))
				{
					if ((*li)->_bCanMove == true)
					{
						return IsLuckySeal((*li)->_ReqInfo.szSubMapName);
					}
				}
			}
			return false;
		}
		else if (src.find("/move") != std::string::npos)
		{
			std::string temp = "/move";
			temp += ' ';
			wsprintf(lpszStr1, src.c_str());
			lpszStr2 = strtok(lpszStr1, temp.c_str());
			if (lpszStr2 == NULL) return false;

			SettingCanMoveMap();
			std::list<CMoveCommandData::MOVEINFODATA*>::iterator li = m_listMoveInfoData.begin();
			for (int i = 0; i < m_iRenderEndTextIndex; i++, li++)
			{
				if (!stricmp(lpszStr2, (*li)->_ReqInfo.szMainMapName))
				{
					if ((*li)->_bCanMove == true)
					{
						return IsLuckySeal((*li)->_ReqInfo.szSubMapName);
					}
				}
			}
			return false;
		}
		else {
			return IsLuckySeal(src);
		}
	}
	return true;
}

void SEASON3B::CNewUIMoveCommandWindow::SetMoveCommandKey(DWORD dwKey)
{
	m_dwMoveCommandKey = dwKey;
}

DWORD SEASON3B::CNewUIMoveCommandWindow::GetMoveCommandKey()
{
	m_dwMoveCommandKey = g_KeyGenerater.GenerateKeyValue(m_dwMoveCommandKey);

	return m_dwMoveCommandKey;
}

void SEASON3B::CNewUIMoveCommandWindow::SetStrifeMap()
{
	std::list<CMoveCommandData::MOVEINFODATA*>::iterator li;

	if (!g_ServerListManager->IsNonPvP())
	{
		int anStrifeIndex[1] = { 42 };
		int i;
		for (li = m_listMoveInfoData.begin(); li != m_listMoveInfoData.end(); advance(li, 1))
		{
			(*li)->_bStrife = false;
			for (i = 0; i < 1; ++i)
			{
				if ((*li)->_ReqInfo.index == anStrifeIndex[i])
				{
					(*li)->_bStrife = true;
					break;
				}
			}
		}
	}
	else
	{
		for (li = m_listMoveInfoData.begin(); li != m_listMoveInfoData.end(); advance(li, 1))
			(*li)->_bStrife = false;
	}
}

void SEASON3B::CNewUIMoveCommandWindow::SettingCanMoveMap()
{
	DWORD iZen;
	int iLevel, iReqLevel, iReqZen;

	ITEM* pEquipedRightRing = &CharacterMachine->Equipment[EQUIPMENT_RING_RIGHT];
	ITEM* pEquipedLeftRing = &CharacterMachine->Equipment[EQUIPMENT_RING_LEFT];
	ITEM* pEquipedHelper = &CharacterMachine->Equipment[EQUIPMENT_HELPER];
	ITEM* pEquipedWing = &CharacterMachine->Equipment[EQUIPMENT_WING];
	BYTE Kind1 = GMItemMng->GetKind1(pEquipedWing->Type);
	BYTE Kind2 = GMItemMng->GetKind2(pEquipedWing->Type);

	std::list<CMoveCommandData::MOVEINFODATA*>::iterator li = m_listMoveInfoData.begin();
	for (int i = 0; i < m_iRenderEndTextIndex; i++, li++)
	{
		if (li == m_listMoveInfoData.end())
		{
			break;
		}
		if (i < m_iRenderStartTextIndex)
		{
			continue;
		}

		(*li)->_bCanMove = false;
		(*li)->_bSelected = false;

		iLevel = CharacterAttribute->Level;
		iZen = CharacterMachine->Gold;
		iReqLevel = (*li)->_ReqInfo.iReqLevel;
		iReqZen = (*li)->_ReqInfo.iReqZen;

		if ((gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_DARK || gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_DARK_LORD
			|| gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_RAGEFIGHTER
			)
			&& (iReqLevel != CharacterAttribute->MaxCharacterLevel))
		{
			iReqLevel = int(float(iReqLevel) * 2.f / 3.f);
		}

		if (iLevel >= iReqLevel && (int)iZen >= iReqZen && (int)Hero->PK < PVP_MURDERER1)
		{
			if (strcmp((*li)->_ReqInfo.szMainMapName, GlobalText[55]) == 0)
			{
				if ((pEquipedHelper->Type == ITEM_HELPER + 37
					|| pEquipedHelper->Type == ITEM_HELPER + 3
					|| pEquipedHelper->Type == ITEM_HELPER + 4
					|| Kind1 == ItemKind1::WINGS
					|| Kind2 == ItemKind2::MINI_WINGS
					|| Kind2 == ItemKind2::WINGS_LVL_1
					|| Kind2 == ItemKind2::WINGS_LVL_2
					|| Kind2 == ItemKind2::WINGS_LVL_3
					|| Kind2 == ItemKind2::LORD_CAPE
					|| Kind2 == ItemKind2::CLOAK_LVL_2
					|| Kind2 == ItemKind2::MONSTER_WINGS
					|| Kind2 == ItemKind2::WINGS_CONQUERORS
					|| Kind2 == ItemKind2::WINGS_ANGEL_AND_DEVIL
					|| Kind2 == ItemKind2::WINGS_LVL_4
					|| Kind2 == ItemKind2::WINGS_POWER
					)
					&& !(pEquipedHelper->Type == ITEM_HELPER + 2)
					&& (g_ChangeRingMgr->CheckBanMoveIcarusMap(pEquipedRightRing->Type, pEquipedLeftRing->Type) == false)
					)
				{
					(*li)->_bCanMove = true;
				}
				else
				{
					(*li)->_bCanMove = false;
				}
			}
			else if (strncmp((*li)->_ReqInfo.szMainMapName, GlobalText[37], strlen(GlobalText[37])) == 0)
			{
				if (pEquipedHelper->Type == ITEM_HELPER + 2 || pEquipedHelper->Type == ITEM_HELPER + 3)
				{
					(*li)->_bCanMove = false;
				}
				else
				{
					(*li)->_bCanMove = true;
				}
			}
			else
			{
				(*li)->_bCanMove = true;
			}
		}

		if ((*li)->_bCanMove && (*li)->_bStrife && 0 == Hero->m_byGensInfluence)
			(*li)->_bCanMove = false;
	}
}

bool SEASON3B::CNewUIMoveCommandWindow::BtnProcess()
{
	int iX, iY;

	if (CheckMouseIn(m_ScrollBtnPos.x, m_ScrollBtnPos.y, MOVECOMMAND_SCROLLBTN_WIDTH, MOVECOMMAND_SCROLLBTN_HEIGHT))
	{
		if (IsPress(VK_LBUTTON))
		{
			m_iScrollBtnMouseEvent = MOVECOMMAND_MOUSEBTN_CLICKED;
			m_iMousePosY = MouseY;
			m_iAcumMoveMouseScrollPixel = 0;
		}
	}

	if (IsRelease(VK_LBUTTON))
	{
		m_iScrollBtnMouseEvent = MOVECOMMAND_MOUSEBTN_NORMAL;
		m_iAcumMoveMouseScrollPixel = 0;
	}

	if (m_iScrollBtnMouseEvent == MOVECOMMAND_MOUSEBTN_CLICKED && m_icurMoveScrBtnPixelperStep > 0)
	{
		int iMoveValue = MouseY - m_iMousePosY;

		if (iMoveValue < 0)
		{
			if (MouseY <= m_ScrollBtnPos.y + (MOVECOMMAND_SCROLLBTN_HEIGHT / 2))
			{
				if (-(iMoveValue) > (m_iTotalMoveScrBtnPixel - m_iRemainMoveScrBtnPixel))
				{
					iMoveValue = -(m_iTotalMoveScrBtnPixel - m_iRemainMoveScrBtnPixel);
				}
				ScrollUp(-iMoveValue);
			}
		}
		else if (iMoveValue > 0)
		{
			if (MouseY >= m_ScrollBtnPos.y + (MOVECOMMAND_SCROLLBTN_HEIGHT / 2))
			{
				if (iMoveValue > m_iRemainMoveScrBtnPixel)
				{
					iMoveValue = m_iRemainMoveScrBtnPixel;
				}
				ScrollDown(iMoveValue);
			}
		}
		m_iMousePosY = MouseY;
	}

	if (CheckMouseIn(m_Pos.x, m_Pos.y, m_MapNameUISize.x, m_MapNameUISize.y) && IsPress(VK_LBUTTON))
	{
		SEASON3B::CNewUIInventoryCtrl::BackupPickedItem();
	}

	const DWORD dwNow = GetTickCount();
	if (dwNow - s_dwLastMoveCheckTick >= 250)
	{
		SettingCanMoveMap();
		s_dwLastMoveCheckTick = dwNow;
	}

	if (CheckMouseIn(m_Pos.x, m_Pos.y, m_MapNameUISize.x, m_MapNameUISize.y))
	{
		if (m_icurMoveScrBtnPixelperStep > 0)
		{
			if (MouseWheel > 0)
			{
				ScrollUp(m_icurMoveScrBtnPixelperStep);
			}
			else if (MouseWheel < 0)
			{
				ScrollDown(m_icurMoveScrBtnPixelperStep);
			}
		}
		MouseWheel = 0;

		const int iListWidth = (m_ScrollBarPos.x - 6) - m_StartMapNamePos.x;
		std::list<CMoveCommandData::MOVEINFODATA*>::iterator li = m_listMoveInfoData.begin();
		int iCurRenderTextIndex = 0;
		for (int i = 0; i < m_iRenderEndTextIndex; i++, li++)
		{
			if (li == m_listMoveInfoData.end())
			{
				break;
			}

			if (i < m_iRenderStartTextIndex)
			{
				continue;
			}

			(*li)->_bSelected = false;

			iX = m_StartMapNamePos.x;
			iY = (m_StartMapNamePos.y - 2) + (m_iRealFontHeight * iCurRenderTextIndex);
			if (CheckMouseIn(iX, iY, iListWidth, m_iRealFontHeight))
			{
				if ((*li)->_bCanMove == true)
				{
					(*li)->_bSelected = true;

					if (SEASON3B::IsRelease(VK_LBUTTON))
					{
						if (IsTheMapInDifferentServer(gMapManager->currentMap, (*li)->_ReqInfo.index))
						{
							SaveOptions();
						}
						SendRequestMoveMap(g_pMoveCommandWindow->GetMoveCommandKey(), (*li)->_ReqInfo.index);

						g_pNewUISystem->Hide(SEASON3B::INTERFACE_MOVEMAP);
						return true;
					}
				}
			}

			iCurRenderTextIndex++;
		}
	}
	return false;
}

bool SEASON3B::CNewUIMoveCommandWindow::UpdateMouseEvent()
{
	// X do canto superior direito, mesmo tamanho e hitbox do Menu do Sistema.
	if (CheckMouseIn((float)m_Pos.x + MOVE_CLOSE_X, (float)m_Pos.y + MOVE_CLOSE_Y,
		(float)MOVE_CLOSE_SIZE, (float)MOVE_CLOSE_SIZE)
		&& SEASON3B::IsRelease(VK_LBUTTON))
	{
		Show(false);
		PlayBuffer(SOUND_CLICK01);
		return false;
	}

	// Botao Fechar inferior.
	if (CheckMouseIn((float)m_Pos.x + MOVE_BTN_X, (float)m_Pos.y + MOVE_BTN_Y,
		(float)MOVE_BTN_WIDTH, (float)MOVE_BTN_HEIGHT))
	{
		if (SEASON3B::IsRelease(VK_LBUTTON))
		{
			Show(false);
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
		return false;
	}

	if (true == BtnProcess())
		return false;

	if (m_iScrollBtnMouseEvent == MOVECOMMAND_MOUSEBTN_CLICKED)
		return false;

	if (CheckMouseIn(m_Pos.x, m_Pos.y, m_MapNameUISize.x, m_MapNameUISize.y))
		return false;

	return true;
}

bool SEASON3B::CNewUIMoveCommandWindow::UpdateKeyEvent()
{
	if (IsVisible())
	{
		if (SEASON3B::IsPress(VK_ESCAPE) == true)
		{
			Show(false);
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
	}
	return true;
}

bool SEASON3B::CNewUIMoveCommandWindow::Update()
{
	if (!IsVisible())
	{
		return true;
	}

	UpdateScrolling();

	return true;
}

void SEASON3B::CNewUIMoveCommandWindow::ScrollUp(int iMoveValue)
{
	if (m_iRemainMoveScrBtnperStep >= m_iTotalMoveScrBtnperStep)
		return;

	int iMovePixel = 0;
	m_iAcumMoveMouseScrollPixel -= iMoveValue;
	if ((-m_iAcumMoveMouseScrollPixel) < m_icurMoveScrBtnPixelperStep)
		return;

	RecursiveCalcScroll(m_iAcumMoveMouseScrollPixel, &iMovePixel, false);

	m_ScrollBtnPos.y += iMovePixel;
	m_iAcumMoveMouseScrollPixel -= iMovePixel;
	s_dwLastMoveCheckTick = 0;
}

void SEASON3B::CNewUIMoveCommandWindow::ScrollDown(int iMoveValue)
{
	if (m_iRemainMoveScrBtnperStep <= 0)
		return;

	int iMovePixel = 0;
	m_iAcumMoveMouseScrollPixel += iMoveValue;
	if (m_iAcumMoveMouseScrollPixel < m_icurMoveScrBtnPixelperStep)
		return;

	RecursiveCalcScroll(m_iAcumMoveMouseScrollPixel, &iMovePixel, true);

	m_iAcumMoveMouseScrollPixel -= iMovePixel;
	m_ScrollBtnPos.y += iMovePixel;
	s_dwLastMoveCheckTick = 0;
}

void SEASON3B::CNewUIMoveCommandWindow::RecursiveCalcScroll(IN int piScrollValue, OUT int* piMovePixel, bool bSign /* = true */)
{
	if (bSign == true)
	{ // DownScroll
		if (m_iRemainMoveScrBtnperStep > 0)
		{
			m_iRemainMoveScrBtnperStep--;
			m_iRemainMoveScrBtnPixel -= m_icurMoveScrBtnPixelperStep;
			piScrollValue -= m_icurMoveScrBtnPixelperStep;
			(*piMovePixel) += m_icurMoveScrBtnPixelperStep;

			if (m_iRemainMoveScrBtnperStep > m_iTotalNumMinMoveScrBtnperStep)
			{
				m_icurMoveScrBtnPixelperStep = m_iMaxMoveScrBtnPixelperStep;
			}
			else
			{
				m_icurMoveScrBtnPixelperStep = m_iMinMoveScrBtnPixelperStep;
			}

			if (piScrollValue >= m_icurMoveScrBtnPixelperStep)
			{
				RecursiveCalcScroll(piScrollValue, piMovePixel, bSign);
			}
		}
		else
		{
			(*piMovePixel) = piScrollValue;
		}
	}
	else
	{ // UpScroll
		if (m_iRemainMoveScrBtnperStep < m_iTotalMoveScrBtnperStep)
		{
			m_iRemainMoveScrBtnperStep++;
			m_iRemainMoveScrBtnPixel += m_icurMoveScrBtnPixelperStep;
			piScrollValue += m_icurMoveScrBtnPixelperStep;
			(*piMovePixel) -= m_icurMoveScrBtnPixelperStep;

			if (m_iRemainMoveScrBtnperStep >= m_iTotalNumMinMoveScrBtnperStep)
			{
				m_icurMoveScrBtnPixelperStep = m_iMaxMoveScrBtnPixelperStep;
			}
			else
			{
				m_icurMoveScrBtnPixelperStep = m_iMinMoveScrBtnPixelperStep;
			}

			if ((-piScrollValue) >= m_icurMoveScrBtnPixelperStep)
			{
				RecursiveCalcScroll(piScrollValue, piMovePixel, bSign);
			}
		}
		else
		{
			(*piMovePixel) = piScrollValue;
		}
	}

	return;
}

void SEASON3B::CNewUIMoveCommandWindow::UpdateScrolling()
{
	const int nItems = (int)m_listMoveInfoData.size();

	m_iRenderStartTextIndex = m_iTotalMoveScrBtnperStep - m_iRemainMoveScrBtnperStep;
	if (m_iRenderStartTextIndex < 0)
		m_iRenderStartTextIndex = 0;

	m_iRenderEndTextIndex = m_iRenderStartTextIndex + MOVECOMMAND_MAX_RENDER_TEXTLINE;
	if (m_iRenderEndTextIndex > nItems)
		m_iRenderEndTextIndex = nItems;
}

void SEASON3B::CNewUIMoveCommandWindow::RenderFrame()
{
	// 1. Moldura externa intacta (fatiada APENAS na horizontal)
	glColor4f(1.f, 1.f, 1.f, 1.f);
	EnableAlphaTest();

	const float fCapW = 64.f;
	const float fTexW = 854.f;
	const float fTexH = 917.f;
	const float fTexCapU = (fCapW / (float)MOVE_FRAME_HEIGHT) * fTexH;

	RenderImageF(IMAGE_MOVECOMMAND_FRAME, (float)m_Pos.x, (float)m_Pos.y,
		fCapW, (float)MOVE_FRAME_HEIGHT,
		0.0, 0.0, fTexCapU, fTexH);

	RenderImageF(IMAGE_MOVECOMMAND_FRAME, (float)m_Pos.x + fCapW, (float)m_Pos.y,
		(float)MOVE_FRAME_WIDTH - (fCapW * 2.f), (float)MOVE_FRAME_HEIGHT,
		fTexCapU, 0.0, fTexW - (fTexCapU * 2.f), fTexH);

	RenderImageF(IMAGE_MOVECOMMAND_FRAME, (float)m_Pos.x + (float)MOVE_FRAME_WIDTH - fCapW, (float)m_Pos.y,
		fCapW, (float)MOVE_FRAME_HEIGHT,
		fTexW - fTexCapU, 0.0, fTexCapU, fTexH);

	// 2. Area interna com RenderColor (respeita g_fScreenRate_x / g_fScreenRate_y)
	glBindTexture(GL_TEXTURE_2D, 0);
	DisableAlphaBlend();

	const float fInnerX = (float)m_Pos.x + 9.f;
	const float fInnerW = (float)MOVE_FRAME_WIDTH - 18.f;
	const float fHeaderTop = (float)m_Pos.y + 27.f;
	const float fHeaderH = 18.f;
	const float fHeaderBottom = fHeaderTop + fHeaderH;
	const float fBoxH = (float)(m_Pos.y + MOVE_INNER_BOTTOM) - fHeaderTop;

	const float fScrollDivX = (float)m_ScrollBarPos.x - 6.f;
	const float fRowFillX = fInnerX + 1.f;
	const float fRowFillW = fScrollDivX - fRowFillX;

	// Fundo escuro totalmente opaco de toda a area interna
	glColor4ub(0x08, 0x09, 0x0e, 0xFF);
	RenderColor(fInnerX, fHeaderTop, fInnerW, fBoxH, 0.0, 0);

	// Efeito zebrado nas linhas impares da lista
	glColor4ub(0x13, 0x16, 0x22, 0xFF);
	for (int r = 1; r < MOVECOMMAND_MAX_RENDER_TEXTLINE; r += 2)
	{
		RenderColor(fRowFillX, (float)(m_StartMapNamePos.y - 2 + (r * m_iRealFontHeight)),
			fRowFillW, (float)m_iRealFontHeight, 0.0, 0);
	}

	// Grade SOMENTE na barra de titulo das colunas ("Em Disputa | Mapa | Nivel | Custo")
	glColor4ub(0x14, 0x17, 0x20, 0xFF);
	RenderColor(fInnerX, fHeaderTop, fInnerW, fHeaderH, 0.0, 0);

	glColor4ub(0x32, 0x36, 0x42, 0xFF);
	RenderColor(fInnerX, fHeaderTop, fInnerW, 1.f, 0.0, 0);
	RenderColor(fInnerX, fHeaderBottom, fInnerW, 1.f, 0.0, 0);
	RenderColor(fInnerX, fHeaderTop, 1.f, fHeaderH + 1.f, 0.0, 0);
	RenderColor(fInnerX + fInnerW - 1.f, fHeaderTop, 1.f, fHeaderH + 1.f, 0.0, 0);

	RenderColor((float)m_Pos.x + MOVE_COL_MAP_X - 4.f, fHeaderTop, 1.f, fHeaderH, 0.0, 0);
	RenderColor((float)m_Pos.x + MOVE_COL_LEVEL_X - 4.f, fHeaderTop, 1.f, fHeaderH, 0.0, 0);
	RenderColor((float)m_Pos.x + MOVE_COL_ZEN_X - 4.f, fHeaderTop, 1.f, fHeaderH, 0.0, 0);
	EndRenderColor();
	glEnable(GL_TEXTURE_2D);

	// 3. Textos do Titulo e Cabecalho das colunas (glColor branco restaurado)
	glColor4f(1.f, 1.f, 1.f, 1.f);
	EnableAlphaTest();
	g_pRenderText->SetBgColor(0);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetTextColor(CLRDW_WHITE);
	g_pRenderText->RenderFont(m_Pos.x + 12.f, m_Pos.y + 10.f, GlobalText[1743], 0, 0, RT3_SORT_LEFT);

	g_pRenderText->SetFont(g_hFont);
	g_pRenderText->SetTextColor(127, 178, 255, 255);
	g_pRenderText->RenderText(m_StrifePos.x, (int)fHeaderTop + 3, GlobalText[2988], MOVE_COL_STATUS_W, 15, RT3_SORT_LEFT);
	g_pRenderText->RenderText(m_MapNamePos.x, (int)fHeaderTop + 3, GlobalText[934], MOVE_COL_MAP_W, 15, RT3_SORT_LEFT);
	g_pRenderText->RenderText(m_ReqLevelPos.x, (int)fHeaderTop + 3, GlobalText[935], MOVE_COL_LEVEL_W, 15, RT3_SORT_CENTER);
	g_pRenderText->RenderText(m_ReqZenPos.x, (int)fHeaderTop + 3, GlobalText[936], MOVE_COL_ZEN_W, 15, RT3_SORT_CENTER);

	// 4. Barra de rolagem
	EnableAlphaBlend();
	const float fTrackX = (float)m_ScrollBarPos.x + 1.f;
	glColor4ub(0x16, 0x1a, 0x2e, 0xFF);
	RenderColor(fTrackX, (float)m_ScrollBarPos.y, 5.f, (float)m_iScrollBarHeightPixel, 0.0, 0);

	if (m_bScrollBtnActive)
	{
		const float fBtnX = (float)m_ScrollBtnPos.x + 3.f;
		const float fBtnY = (float)m_ScrollBtnPos.y;
		const float fBtnW = 9.f;
		const float fBtnH = (float)MOVECOMMAND_SCROLLBTN_HEIGHT;

		if (m_iScrollBtnMouseEvent == MOVECOMMAND_MOUSEBTN_CLICKED)
			glColor4ub(0x22, 0x27, 0x49, 0xFF);
		else
			glColor4ub(0x3b, 0x42, 0x7c, 0xFF);
		RenderColor(fBtnX, fBtnY, fBtnW, fBtnH, 0.0, 0);

		glColor4ub(0x4a, 0x54, 0x9e, 0xFF);
		RenderColor(fBtnX, fBtnY, fBtnW, 1.f, 0.0, 0);
		RenderColor(fBtnX, fBtnY, 1.f, fBtnH, 0.0, 0);
		RenderColor(fBtnX, fBtnY + fBtnH - 1.f, fBtnW, 1.f, 0.0, 0);
		RenderColor(fBtnX + fBtnW - 1.f, fBtnY, 1.f, fBtnH, 0.0, 0);
	}

	EndRenderColor();
	EnableAlphaTest();
	glColor4f(1.f, 1.f, 1.f, 1.f);
}

void SEASON3B::CNewUIMoveCommandWindow::RenderSystemMenuButton(float x, float y, float width, float height)
{
	EnableAlphaBlend();

	// Copia exata do botao do Menu do Sistema (NewUIMenuUser::RenderButton).
	glColor4ub(0x42, 0x4c, 0x88, 0xFF);
	RenderColor(x, y, width, height, 0.0, 0);

	glColor4ub(0x40, 0x48, 0x8e, 0xFF);
	RenderColor(x, y, width, 1.f, 0.0, 0);
	RenderColor(x, y, 1.f, height, 0.0, 0);
	RenderColor(x, y + height - 1, width, 1.f, 0.0, 0);
	RenderColor(x + width - 1, y, 1.f, height, 0.0, 0);
	EndRenderColor();

	EnableAlphaTest();
	glColor4f(1.f, 1.f, 1.f, 1.f);
}

bool SEASON3B::CNewUIMoveCommandWindow::Render()
{
	EnableAlphaTest();
	glColor4f(1.f, 1.f, 1.f, 1.f);

	g_pRenderText->SetFont(g_hFont);
	g_pRenderText->SetTextColor(255, 255, 255, 255);

	RenderFrame();

	std::list<CMoveCommandData::MOVEINFODATA*>::iterator li = m_listMoveInfoData.begin();
	int iX, iY;

	int iLevel = CharacterAttribute->Level;
	DWORD iZen = CharacterMachine->Gold;
	int iReqLevel;
	char szText[24];

	const float fHoverLeft = (float)m_Pos.x + 10.f;
	const float fHoverRight = (float)m_ScrollBarPos.x - 6.f;
	const int iListWidth = (int)(fHoverRight - fHoverLeft);

	int iHoverRow = -1;
	const int iListStartY = m_StartMapNamePos.y - 2;
	if (CheckMouseIn(m_StartMapNamePos.x, iListStartY,
		iListWidth, MOVECOMMAND_MAX_RENDER_TEXTLINE * m_iRealFontHeight))
	{
		iHoverRow = (MouseY - iListStartY) / m_iRealFontHeight;
	}

	int iCurRenderTextIndex = 0;
	for (int i = 0; i < m_iRenderEndTextIndex; i++, li++)
	{
		if (li == m_listMoveInfoData.end())
		{
			break;
		}

		if (i < m_iRenderStartTextIndex)
		{
			continue;
		}

		iX = m_StartMapNamePos.x;
		iY = m_StartMapNamePos.y + (m_iRealFontHeight * iCurRenderTextIndex);
		bool bIsHover = (iCurRenderTextIndex == iHoverRow);

		if (bIsHover)
		{
			EnableAlphaBlend();
			if ((*li)->_bCanMove)
				glColor4f(1.f, 0.85f, 0.15f, 1.f);
			else
				glColor4f(0.75f, 0.15f, 0.15f, 1.f);

			RenderColor(fHoverLeft, (float)iY - 2.f,
				fHoverRight - fHoverLeft,
				(float)m_iRealFontHeight, 0.0, 0);
			EndRenderColor();
			glColor4f(1.f, 1.f, 1.f, 1.f);
			EnableAlphaTest();
		}

		iReqLevel = (*li)->_ReqInfo.iReqLevel;
		if ((gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_DARK || gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_DARK_LORD
#ifdef PBG_ADD_NEWCHAR_MONK
			|| gCharacterManager.GetBaseClass(CharacterAttribute->Class) == CLASS_RAGEFIGHTER
#endif //PBG_ADD_NEWCHAR_MONK
			)
			&& (iReqLevel != CharacterAttribute->MaxCharacterLevel))
		{
			iReqLevel = int(float(iReqLevel) * 2.f / 3.f);
		}

		if ((*li)->_bCanMove == true)
		{
			if (bIsHover)
				g_pRenderText->SetTextColor(15, 18, 30, 255);
			else
				g_pRenderText->SetTextColor(255, 255, 255, 255);

			if ((*li)->_bStrife)
				g_pRenderText->RenderText(m_StrifePos.x, iY, GlobalText[2987], MOVE_COL_STATUS_W, m_iRealFontHeight, RT3_SORT_LEFT);
			g_pRenderText->RenderText(m_MapNamePos.x, iY, (*li)->_ReqInfo.szMainMapName, MOVE_COL_MAP_W, m_iRealFontHeight, RT3_SORT_LEFT);
			itoa(iReqLevel, szText, 10);
			g_pRenderText->RenderText(m_ReqLevelPos.x, iY, szText, MOVE_COL_LEVEL_W, m_iRealFontHeight, RT3_SORT_CENTER);
			itoa((*li)->_ReqInfo.iReqZen, szText, 10);
			g_pRenderText->RenderText(m_ReqZenPos.x, iY, szText, MOVE_COL_ZEN_W, m_iRealFontHeight, RT3_SORT_CENTER);
		}
		else
		{
			g_pRenderText->SetTextColor(164, 39, 17, 255);

			if ((*li)->_bStrife)
				g_pRenderText->RenderText(m_StrifePos.x, iY, GlobalText[2987], MOVE_COL_STATUS_W, m_iRealFontHeight, RT3_SORT_LEFT);

			g_pRenderText->RenderText(m_MapNamePos.x, iY, (*li)->_ReqInfo.szMainMapName, MOVE_COL_MAP_W, m_iRealFontHeight, RT3_SORT_LEFT);

			itoa(iReqLevel, szText, 10);
			if (iReqLevel > iLevel)
			{
				g_pRenderText->SetTextColor(255, 51, 26, 255);
			}
			else
			{
				g_pRenderText->SetTextColor(164, 39, 17, 255);
			}
			g_pRenderText->RenderText(m_ReqLevelPos.x, iY, szText, MOVE_COL_LEVEL_W, m_iRealFontHeight, RT3_SORT_CENTER);

			itoa((*li)->_ReqInfo.iReqZen, szText, 10);
			if ((*li)->_ReqInfo.iReqZen > (int)iZen)
			{
				g_pRenderText->SetTextColor(255, 51, 26, 255);
			}
			else
			{
				g_pRenderText->SetTextColor(164, 39, 17, 255);
			}
			g_pRenderText->RenderText(m_ReqZenPos.x, iY, szText, MOVE_COL_ZEN_W, m_iRealFontHeight, RT3_SORT_CENTER);
		}

		iCurRenderTextIndex++;
	}

	// Botao "Fechar" inferior
	RenderSystemMenuButton((float)m_Pos.x + MOVE_BTN_X, (float)m_Pos.y + MOVE_BTN_Y,
		(float)MOVE_BTN_WIDTH, (float)MOVE_BTN_HEIGHT);
	glColor4f(1.f, 1.f, 1.f, 1.f);
	g_pRenderText->SetBgColor(0);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetTextColor(CLRDW_WHITE);
	g_pRenderText->RenderText((float)m_Pos.x + MOVE_BTN_X, (float)m_Pos.y + MOVE_BTN_Y,
		GlobalText[1002], (float)MOVE_BTN_WIDTH, (float)MOVE_BTN_HEIGHT, RT3_SORT_CENTER);
	g_pRenderText->SetFont(g_hFont);

	DisableAlphaBlend();
	return true;
}

void SEASON3B::CNewUIMoveCommandWindow::OpenningProcess()
{
	SetPos(m_Pos.x, m_Pos.y);
	SetStrifeMap();
	s_dwLastMoveCheckTick = GetTickCount();
	SettingCanMoveMap();

	m_iScrollBtnMouseEvent = MOVECOMMAND_MOUSEBTN_NORMAL;
	m_ScrollBtnPos.y = m_ScrollBtnStartPos.y;
	UpdateScrolling();
}

void SEASON3B::CNewUIMoveCommandWindow::ClosingProcess()
{

}

float SEASON3B::CNewUIMoveCommandWindow::GetLayerDepth()
{
	return 8.3f;
}

void SEASON3B::CNewUIMoveCommandWindow::LoadImages()
{
	LoadBitmap("Interface\\HUD\\top_back_3.tga", IMAGE_MOVECOMMAND_FRAME, GL_LINEAR);
}

void CNewUIMoveCommandWindow::UnloadImages()
{
	DeleteBitmap(IMAGE_MOVECOMMAND_FRAME);
}

BOOL CNewUIMoveCommandWindow::IsTheMapInDifferentServer(const int iFromMapIndex, const int iToMapIndex) const
{
	BOOL bInOtherServer = FALSE;

	switch (iFromMapIndex)
	{
	case WD_30BATTLECASTLE:
	case WD_79UNITEDMARKETPLACE:
		bInOtherServer = TRUE;
		break;
	default:
		break;
	}

	switch (iToMapIndex)
	{
	case 24:
	case 44:
		bInOtherServer = TRUE;
		break;
	default:
		break;
	}

	return bInOtherServer;
}

int CNewUIMoveCommandWindow::GetMapIndexFromMovereq(const char* pszMapName)
{
	if (pszMapName == NULL)
		return -1;

	int iMapIndex = -1;
	std::list<CMoveCommandData::MOVEINFODATA*>::iterator li;
	for (li = m_listMoveInfoData.begin(); li != m_listMoveInfoData.end(); li++)
	{
		if (stricmp((*li)->_ReqInfo.szMainMapName, pszMapName) == 0 || stricmp((*li)->_ReqInfo.szSubMapName, pszMapName) == 0)
		{
			iMapIndex = (*li)->_ReqInfo.index;
			break;
		}
	}

	return iMapIndex;
}