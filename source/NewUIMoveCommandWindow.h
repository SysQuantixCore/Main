// NewUIMoveCommandWindow.h: interface for the CNewUIMoveCommandWindow class.
//////////////////////////////////////////////////////////////////////
#pragma once

#include "NewUIBase.h"
#include "NewUIManager.h"
#include "MoveCommandData.h"
#include "NewUIChatLogWindow.h"

namespace SEASON3B
{
	class CNewUIMoveCommandWindow : public CNewUIObj
	{
		enum IMAGE_LIST
		{
			IMAGE_MOVECOMMAND_FRAME = BITMAP_IMAGE_FRAME_EMU + 3,						// top_back_3.tga (menu do sistema)
		};

		enum
		{
			MOVECOMMAND_SCROLLBTN_WIDTH = 15,
			MOVECOMMAND_SCROLLBTN_HEIGHT = 30,
			MOVECOMMAND_SCROLLBAR_TOP_WIDTH = 7,
			MOVECOMMAND_MAX_RENDER_TEXTLINE = 8,

			// Dimensoes da janela e controles
			MOVE_FRAME_WIDTH = 330,
			MOVE_FRAME_HEIGHT = 225,
			MOVE_CLOSE_X = 307,
			MOVE_CLOSE_Y = 4,
			MOVE_CLOSE_SIZE = 18,
			MOVE_BTN_X = 125,
			MOVE_BTN_Y = 183,
			MOVE_BTN_WIDTH = 80,
			MOVE_BTN_HEIGHT = 22,

			// Termina imediatamente abaixo da 8a linha (Dungeon), acima do botao Fechar.
			MOVE_INNER_BOTTOM = 165,

			// Colunas da planilha (relativas ao painel).
			MOVE_COL_STATUS_X = 16,
			MOVE_COL_STATUS_W = 74,
			MOVE_COL_MAP_X = 92,
			MOVE_COL_MAP_W = 124,
			MOVE_COL_LEVEL_X = 218,
			MOVE_COL_LEVEL_W = 42,
			MOVE_COL_ZEN_X = 262,
			MOVE_COL_ZEN_W = 44,
		};

		enum MOVECOMMAND_MOUSE_EVENT
		{
			MOVECOMMAND_MOUSEBTN_NORMAL = 0,
			MOVECOMMAND_MOUSEBTN_OVER,
			MOVECOMMAND_MOUSEBTN_CLICKED,
		};
	private:

		//$$AUTO_BUILD_LINE_ SHUFFLE_BEGIN
		CNewUIManager* m_pNewUIMng;
		POINT						m_Pos;
		int							m_iRealFontHeight;
		std::list<CMoveCommandData::MOVEINFODATA*>	m_listMoveInfoData;
		POINT						m_StartUISubjectName;
		POINT						m_StartMapNamePos;
		POINT						m_MapNameUISize;
		POINT						m_StrifePos;
		POINT						m_MapNamePos;
		POINT						m_ReqLevelPos;
		POINT						m_ReqZenPos;
		POINT						m_ScrollBarPos;
		POINT						m_ScrollBtnStartPos;
		POINT						m_ScrollBtnPos;
		int							m_iScrollBarHeightPixel;
		int							m_iRenderStartTextIndex;
		int							m_iRenderEndTextIndex;
		int							m_iNumPage;
		int							m_iTotalMoveScrBtnPixel;
		int							m_iRemainMoveScrBtnPixel;
		int							m_icurMoveScrBtnPixelperStep;
		int							m_iMaxMoveScrBtnPixelperStep;
		int							m_iMinMoveScrBtnPixelperStep;
		int							m_iTotalMoveScrBtnperStep;
		int							m_iRemainMoveScrBtnperStep;
		int							m_iTotalNumMinMoveScrBtnperStep;
		int							m_iAcumMoveMouseScrollPixel;
		int							m_iMousePosY;
		int							m_iScrollBtnMouseEvent;
		bool						m_bScrollBtnActive;
		DWORD						m_dwMoveCommandKey;

	public:
		CNewUIMoveCommandWindow();
		virtual ~CNewUIMoveCommandWindow();

		bool Create(CNewUIManager* pNewUIMng, int x, int y);
		void Release();

		void SetPos(int x, int y);

		bool UpdateMouseEvent();
		bool UpdateKeyEvent();
		bool Update();
		bool Render();

		bool BtnProcess();

		virtual void OpenningProcess();
		void ClosingProcess();
		float GetLayerDepth();

		bool IsLuckySealBuff();
		bool IsMapMove(const std::string& src);

		void SetMoveCommandKey(DWORD dwKey);
		DWORD GetMoveCommandKey();

		BOOL IsTheMapInDifferentServer(const int iFromMapIndex, const int iToMapIndex) const;
		int GetMapIndexFromMovereq(const char* pszMapName);


	private:
		void SetStrifeMap();
		void SettingCanMoveMap();
		void RenderFrame();
		void RenderSystemMenuButton(float x, float y, float width, float height);
		void UpdateScrolling();
		void ScrollUp(int iMoveValue);
		void ScrollDown(int iMoveValue);
		void RecursiveCalcScroll(IN int piScrollValue, OUT int* piMovePixel, bool bSign = true);
		void LoadImages();
		void UnloadImages();
	};
};