/*
Framework.cpp -- base menu fullscreen root window
Copyright (C) 2017 a1batross

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
#include "Framework.h"
#include "PicButton.h"

// menu banners used fiexed rectangle (virtual screenspace at 640x480)
#define UI_BANNER_POSX		72
#define UI_BANNER_POSY		72
#define UI_BANNER_WIDTH		736
#define UI_BANNER_HEIGHT		128

CMenuFramework::CMenuFramework( const char *name ) : BaseClass( name )
{
	memset( m_apBtns, 0, sizeof( m_apBtns ) );
	m_iBtnsNum = 0;
	bannerAnimDirection = ANIM_NO;
	m_bDragging = false;
	m_dragOffset = Point( 0, 0 );
}

CMenuFramework::~CMenuFramework()
{
	for( int i = 0; i < m_iBtnsNum; i++ )
	{
		RemoveItem( *( m_apBtns[i] ) );
		delete m_apBtns[i];
		m_apBtns[i] = NULL;
	}
}

void CMenuFramework::Show()
{
	m_bDragging = false;
	BaseClass::Show();
}

void CMenuFramework::Draw()
{
	static int statusFadeTime;
	static CMenuBaseItem *lastItem;
	CMenuBaseItem *item;

	BaseClass::Draw();

	item = ItemAtCursor();
	// a1ba: maybe this should be somewhere else?
	if( item != lastItem )
	{
		if( item ) item->m_iLastFocusTime = uiStatic.realTime;
		statusFadeTime = uiStatic.realTime;

		lastItem = item;
	}

	// draw status text if status text isn't rendered at right side of an item
	// ideally, framework shouldn't even know about this but since everything
	// WON-styled goes here, let's leave it here...
	if( item && item == lastItem && !FBitSet( item->iFlags, QMF_NOTIFY ) && item->szStatusText != NULL )
	{
		float alpha = bound( 0, ((( uiStatic.realTime - statusFadeTime ) - 100 ) * 0.01f ), 1 );
		int r, g, b, x, len;

		EngFuncs::ConsoleStringLen( item->szStatusText, &len, NULL );

		UnpackRGB( r, g, b, uiColorHelp );
		EngFuncs::DrawSetTextColor( r, g, b, alpha * 255 );
		x = ( ScreenWidth - len ) * 0.5f; // centering

		EngFuncs::DrawConsoleString( x, uiStatic.yOffset + 720 * uiStatic.scaleY, item->szStatusText );
	}
	else statusFadeTime = uiStatic.realTime;
}

void CMenuFramework::Hide()
{
	BaseClass::Hide();
}

void CMenuFramework::Init()
{
	BaseClass::Init();
	pos.x = uiStatic.xOffset;
	pos.y = uiStatic.yOffset;
	size.w = uiStatic.width;
	size.h = 768;
}

void CMenuFramework::VidInit()
{
	pos.x = uiStatic.xOffset;
	pos.y = uiStatic.yOffset;
	size.w = uiStatic.width;
	size.h = 768;
	m_bDragging = false;
	m_dragOffset = Point( 0, 0 );
	BaseClass::VidInit();
	CenterDialog();
}

CMenuPicButton * CMenuFramework::AddButton(const char *szName, const char *szStatus, EDefaultBtns buttonPicId, CEventCallback onReleased, int iFlags)
{
	if( m_iBtnsNum >= MAX_FRAMEWORK_PICBUTTONS )
	{
		Host_Error( "Too many pic buttons in framework!" );
		return NULL;
	}

	CMenuPicButton *btn = new CMenuPicButton();

	btn->SetNameAndStatus( szName, szStatus );
	btn->SetPicture( buttonPicId );
	btn->iFlags |= iFlags;
	btn->onReleased = onReleased;
	btn->SetCoord( 72, 230 + m_iBtnsNum * 50 );
	AddItem( btn );

	m_apBtns[m_iBtnsNum++] = btn;

	return btn;
}

CMenuPicButton * CMenuFramework::AddButton( const char *szName, const char *szStatus, const char *szButtonPath, CEventCallback onReleased, int iFlags, int hotkey )
{
	if( m_iBtnsNum >= MAX_FRAMEWORK_PICBUTTONS )
	{
		Host_Error( "Too many pic buttons in framework!" );
		return NULL;
	}

	CMenuPicButton *btn = new CMenuPicButton();

	btn->SetNameAndStatus( szName, szStatus );
	btn->SetPicture( szButtonPath, hotkey );
	btn->iFlags |= iFlags;
	btn->onReleased = onReleased;
	btn->SetCoord( 72, 230 + m_iBtnsNum * 50 );
	AddItem( btn );

	m_apBtns[m_iBtnsNum++] = btn;

	return btn;
}

void CMenuFramework::RealignButtons( void )
{
	for( int i = 0, j = 0; i < m_iBtnsNum; i++ )
	{
		if( !m_apBtns[i]->IsVisible())
			continue;

		m_apBtns[i]->SetCoord( 72, 230 + j * 50 );
		m_apBtns[i]->CalcPosition();
		j++;
	}
}

bool CMenuFramework::ComputeDialogRect( Point &outPos, Size &outSize ) const
{
	if( szName && !strcmp( szName, "CMenuMain" ))
		return false;

	int minX = 999999, minY = 999999;
	int maxX = -999999, maxY = -999999;
	bool found = false;

	for( int i = 0; i < m_pItems.Count(); i++ )
	{
		const CMenuBaseItem *it = m_pItems[i];
		if( !it || it == &banner || !it->IsVisible() || ( it->iFlags & QMF_DISABLESCAILING ))
			continue;

		Point p = it->GetRenderPosition();
		Size  s = it->GetRenderSize();
		if( s.w <= 0 && s.h <= 0 )
			continue;

		// Include label space above fields/tables
		int topY = p.y - (int)( 24 * uiStatic.scaleY );
		if( p.x < minX ) minX = p.x;
		if( topY < minY ) minY = topY;
		if( p.x + s.w > maxX ) maxX = p.x + s.w;
		if( p.y + s.h > maxY ) maxY = p.y + s.h;
		found = true;
	}

	if( !found )
		return false;

	int padX = (int)( 22 * uiStatic.scaleX );
	int titleH = (int)( 32 * uiStatic.scaleY );
	int padTop = titleH + (int)( 16 * uiStatic.scaleY );
	int padBottom = (int)( 20 * uiStatic.scaleY );

	outPos.x = minX - padX;
	outPos.y = minY - padTop;
	outSize.w = ( maxX - minX ) + padX * 2;
	outSize.h = ( maxY - minY ) + padTop + padBottom;
	return true;
}

void CMenuFramework::CenterDialog()
{
	Point winPos;
	Size winSize;
	if( !ComputeDialogRect( winPos, winSize ))
		return;

	int targetX = ( ScreenWidth - winSize.w ) / 2;
	int targetY = ( ScreenHeight - winSize.h ) / 2;
	int dx = targetX - winPos.x;
	int dy = targetY - winPos.y;
	if( dx == 0 && dy == 0 )
		return;

	m_dragOffset.x += dx;
	m_dragOffset.y += dy;
	VidInitItems();
}

void CMenuFramework::Think()
{
	if( m_bDragging )
	{
		int dx = uiStatic.cursorX - m_dragLastCursor.x;
		int dy = uiStatic.cursorY - m_dragLastCursor.y;
		if( dx != 0 || dy != 0 )
		{
			m_dragOffset.x += dx;
			m_dragOffset.y += dy;
			m_dragLastCursor = Point( uiStatic.cursorX, uiStatic.cursorY );
			VidInitItems();
		}
	}
	BaseClass::Think();
}

bool CMenuFramework::KeyUp( int key )
{
	if( key == K_MOUSE1 && m_bDragging )
	{
		m_bDragging = false;
		return true;
	}
	return BaseClass::KeyUp( key );
}

bool CMenuFramework::KeyDown( int key )
{
	if( key == K_MOUSE1 )
	{
		Point winPos;
		Size winSize;
		if( ComputeDialogRect( winPos, winSize ))
		{
			int titleH = (int)( 32 * uiStatic.scaleY );
			int closeSize = titleH - 8;
			Point closePos( winPos.x + winSize.w - closeSize - 4, winPos.y + 4 );

			// Click on [X] close button in title bar
			if( UI_CursorInRect( closePos, Size( closeSize, closeSize )))
			{
				Hide();
				return true;
			}

			// Drag by title bar
			if( UI_CursorInRect( winPos, Size( winSize.w, titleH )))
			{
				m_bDragging = true;
				m_dragLastCursor = Point( uiStatic.cursorX, uiStatic.cursorY );
				return true;
			}
		}
	}

	bool b = BaseClass::KeyDown( key );

	if( UI::Key::IsEscape( key ))
	{
		const CMenuBaseWindow *newWindow = WindowStack()->Current();

		if( newWindow != nullptr && newWindow != this && newWindow->IsRoot() )
		{
			PrepareBannerAnimation( ANIM_CLOSING, nullptr );
		}
	}

	return b;
}

void CMenuFramework::PrepareBannerAnimation( EAnimation direction, CMenuPicButton *initiator )
{
	// banner is not present, ignore
	if( banner.Parent() != this )
		return;

	bannerAnimDirection = direction;
	if( initiator )
	{
		bannerRects[0].pt = initiator->GetRenderPosition();
		bannerRects[0].sz = initiator->GetRenderSize();

		bannerRects[1].pt = banner.GetRenderPosition();
		bannerRects[1].sz = banner.GetRenderSize();

		banner.szName = initiator->szName;
	}
}

bool CMenuFramework::DrawAnimation()
{
	bool b = CMenuBaseWindow::DrawAnimation( );

	if( bannerAnimDirection != ANIM_NO )
	{
		float frac;

		if( bannerAnimDirection == ANIM_OPENING )
			frac = ( uiStatic.realTime - m_iTransitionStartTime ) / TTT_PERIOD;
		else
			frac = 1.0f - ( uiStatic.realTime - m_iTransitionStartTime ) / TTT_PERIOD;
		Rect r = Rect::Lerp( bannerRects[0], bannerRects[1], frac );

		banner.Draw( r.pt, r.sz );
	}

	if( b )
		bannerAnimDirection = ANIM_NO;

	return b;
}

CMenuFramework::CMenuBannerBitmap::CMenuBannerBitmap()
{
	// decoration, must not take keyboard focus
	SetBits( iFlags, QMF_INACTIVE );
	SetRect( UI_BANNER_POSX, UI_BANNER_POSY, UI_BANNER_WIDTH, UI_BANNER_HEIGHT );
}

void CMenuFramework::CMenuBannerBitmap::SetPicture(const char *pic)
{
	if( uiStatic.lowmemory || uiStatic.hideBanners )
		return;

	image.Load( pic );
}

void CMenuFramework::CMenuBannerBitmap::Draw( Point pt, Size sz )
{
	// Steam CS 1.6 VGUI2 olive-green draggable floating dialog window
	CMenuFramework *pParent = (CMenuFramework *)Parent();
	if( !pParent )
		return;

	Point winPos;
	Size  winSize;
	if( !pParent->ComputeDialogRect( winPos, winSize ))
		return;

	int titleH = (int)( 32 * uiStatic.scaleY );

	const unsigned int colBg           = 0xF54C5844; // ControlBG (76, 88, 68)
	const unsigned int colTitleBg      = 0xF83E4637; // WindowBG (62, 70, 55)
	const unsigned int colBorderBright = 0xFF889180; // BorderBright (136, 145, 128)
	const unsigned int colBorderDark   = 0xFF282E22; // BorderDark (40, 46, 34)
	const unsigned int colTitleText    = 0xFFD8DED3; // BaseText (216, 222, 211)

	// Main dialog panel
	UI_FillRect( winPos, winSize, colBg );
	// Title bar strip
	UI_FillRect( winPos, Size( winSize.w, titleH ), colTitleBg );
	UI_FillRect( Point( winPos.x, winPos.y + titleH ), Size( winSize.w, 1 ), colBorderDark );

	// 1px VGUI2 outer bevel (bright top/left, dark bottom/right)
	UI_FillRect( winPos, Size( winSize.w, 1 ), colBorderBright );
	UI_FillRect( winPos, Size( 1, winSize.h ), colBorderBright );
	UI_FillRect( Point( winPos.x, winPos.y + winSize.h - 1 ), Size( winSize.w, 1 ), colBorderDark );
	UI_FillRect( Point( winPos.x + winSize.w - 1, winPos.y ), Size( 1, winSize.h ), colBorderDark );

	// [X] close button in top-right of title bar
	int closeSize = titleH - 8;
	Point closePos( winPos.x + winSize.w - closeSize - 4, winPos.y + 4 );
	bool closeHover = UI_CursorInRect( closePos, Size( closeSize, closeSize ));
	UI_FillRect( closePos, Size( closeSize, closeSize ), closeHover ? 0xFF5A6A50 : 0xFF4C5844 );
	UI_FillRect( closePos, Size( closeSize, 1 ), colBorderBright );
	UI_FillRect( closePos, Size( 1, closeSize ), colBorderBright );
	UI_FillRect( Point( closePos.x, closePos.y + closeSize - 1 ), Size( closeSize, 1 ), colBorderDark );
	UI_FillRect( Point( closePos.x + closeSize - 1, closePos.y ), Size( 1, closeSize ), colBorderDark );
	UI_DrawString( uiStatic.hSmallFont, closePos, Size( closeSize, closeSize ), "X", closeHover ? 0xFFFFFFFF : colTitleText, (int)( 16 * uiStatic.scaleY ), QM_CENTER, ETF_FORCECOL );

	const char *title = ( szName && szName[0] ) ? szName : ( pParent->szName ? pParent->szName : "" );
	if( title && !strncmp( title, "CMenu", 5 ))
		title += 5;

	if( title && title[0] )
	{
		Point titlePt( winPos.x + (int)( 12 * uiStatic.scaleX ), winPos.y + (int)( 5 * uiStatic.scaleY ));
		Size  titleSz( winSize.w - closeSize - (int)( 24 * uiStatic.scaleX ), titleH );
		UI_DrawString( uiStatic.hSmallFont, titlePt, titleSz, title, colTitleText, (int)( 18 * uiStatic.scaleY ), QM_LEFT, ETF_NOSIZELIMIT | ETF_FORCECOL );
	}
}

void CMenuFramework::CMenuBannerBitmap::Draw()
{
	CMenuFramework *pParent = (CMenuFramework *)Parent();

	if (pParent && (pParent->bannerAnimDirection == ANIM_OPENING || pParent->eTransitionType == ANIM_OPENING))
		return;

	Draw( m_scPos, m_scSize );
}

