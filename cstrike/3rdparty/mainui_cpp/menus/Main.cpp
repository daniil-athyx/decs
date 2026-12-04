/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "Framework.h"
#include "Action.h"
#include "YesNoMessageBox.h"
#include "keydefs.h"
#include "MenuStrings.h"
#include "gameinfo.h"

// Steam Counter-Strike 1.6 VGUI2 main menu (matches cstrike/resource/GameMenu.res + TrackerScheme.res)
static const unsigned int CS16_MENU_COLOR       = 0xFFC8C8C8; // InGameDesktop MenuColor (200 200 200 255)
static const unsigned int CS16_MENU_ARMED_COLOR = 0xFFFFFFFF; // InGameDesktop ArmedMenuColor (255 255 255 255)

class CMenuMain : public CMenuFramework
{
public:
	CMenuMain() : CMenuFramework( "CMenuMain" ) { }

	bool KeyDown( int key ) override;

	void QuitDialogCb();

private:
	void _Init() override;
	void _VidInit() override;
	void Think() override;

	void VidInit( bool connected );
	void StyleMenuItem( CMenuAction &item, const char *label );

	void DisconnectCb();
	void DisconnectDialogCb();

	CMenuAction resumeGame;
	CMenuAction disconnect;
	CMenuAction newGame;
	CMenuAction findServers;
	CMenuAction options;
	CMenuAction quit;

	CMenuYesNoMessageBox dialog;
};

void CMenuMain::StyleMenuItem( CMenuAction &item, const char *label )
{
	item.SetNameAndStatus( label, NULL );
	item.iFlags = QMF_DISABLESCAILING;
	item.eFocusAnimation = QM_HIGHLIGHTIFFOCUS;
	item.eTextAlignment = QM_LEFT;
	item.colorBase = CS16_MENU_COLOR;
	item.colorFocus = CS16_MENU_ARMED_COLOR;
	item.bIgnoreColorstring = true;
	item.charSize = 18;
	item.font = uiStatic.hBoldFont;
}

void CMenuMain::QuitDialogCb()
{
	if( CL_IsActive() && EngFuncs::GetCvarFloat( "host_serverstate" ) && EngFuncs::GetCvarFloat( "maxplayers" ) == 1.0f )
		dialog.SetMessage( L( "StringsList_235" ) );
	else
		dialog.SetMessage( L( "GameUI_QuitConfirmationText" ) );

	dialog.onPositive.SetCommand( false, "quit \"menu dialog\"\n" );
	dialog.Show();
}

void CMenuMain::DisconnectCb()
{
	EngFuncs::ClientCmd( false, "disconnect\n" );
	VidInit( false );
	CalcPosition();
	CalcSizes();
	VidInitItems();
}

void CMenuMain::DisconnectDialogCb()
{
	dialog.onPositive = VoidCb( &CMenuMain::DisconnectCb );
	dialog.SetMessage( L( "Really disconnect?" ) );
	dialog.Show();
}

bool CMenuMain::KeyDown( int key )
{
	if( UI::Key::IsEscape( key ) )
	{
		if( CL_IsActive() )
		{
			if( !dialog.IsVisible() )
				UI_CloseMenu();
		}
		else
		{
			QuitDialogCb();
		}
		return true;
	}
	return CMenuFramework::KeyDown( key );
}

void CMenuMain::_Init( void )
{
	StyleMenuItem( resumeGame, "Resume Game" );
	resumeGame.onReleased = UI_CloseMenu;

	StyleMenuItem( disconnect, "Disconnect" );
	disconnect.onReleased = VoidCb( &CMenuMain::DisconnectDialogCb );

	StyleMenuItem( newGame, "New Game" );
	newGame.onReleased = UI_CreateGame_Menu;

	StyleMenuItem( findServers, "Find Servers" );
	findServers.onReleased = UI_InternetGames_Menu;

	StyleMenuItem( options, "Options" );
	options.onReleased = UI_Options_Menu;

	StyleMenuItem( quit, "Quit" );
	quit.onReleased = VoidCb( &CMenuMain::QuitDialogCb );

	dialog.Link( this );

	AddItem( resumeGame );
	AddItem( disconnect );
	AddItem( newGame );
	AddItem( findServers );
	AddItem( options );
	AddItem( quit );
}

void CMenuMain::VidInit( bool connected )
{
	// Exact CS 1.6 TrackerScheme.res InGameDesktop + MenuLarge in screen pixels:
	// GameMenuInset = 32, MenuItemHeight = 28, Verdana 18pt weight 1000 antialias 0
	const int x = 32;
	const int itemH = 28;
	const int itemW = 240;
	const int step = 28;
	int y = ScreenHeight - 32 - itemH;

	// Refresh bold font handle after vidinit
	resumeGame.font = uiStatic.hBoldFont;
	disconnect.font = uiStatic.hBoldFont;
	newGame.font = uiStatic.hBoldFont;
	findServers.font = uiStatic.hBoldFont;
	options.font = uiStatic.hBoldFont;
	quit.font = uiStatic.hBoldFont;

	quit.SetRect( x, y, itemW, itemH );
	y -= step;

	options.SetRect( x, y, itemW, itemH );
	y -= step;

	findServers.SetRect( x, y, itemW, itemH );
	y -= step;

	newGame.SetRect( x, y, itemW, itemH );
	y -= step;

	if( connected )
	{
		y -= step / 2; // separator gap from GameMenu.res ("8")
		disconnect.SetRect( x, y, itemW, itemH );
		y -= step;
		resumeGame.SetRect( x, y, itemW, itemH );
	}

	resumeGame.SetVisibility( connected );
	disconnect.SetVisibility( connected );
}

void CMenuMain::_VidInit()
{
	VidInit( CL_IsActive() );
}

void CMenuMain::Think()
{
	CMenuFramework::Think();
}

ADD_MENU( menu_main, CMenuMain, UI_Main_Menu );

static void UI_QuitDialog_f( void )
{
	if( !CL_IsActive() )
	{
		EngFuncs::ClientCmd( false, "quit \"menu\"\n" );
		return;
	}

	if( !UI_IsVisible() )
		UI_Main_Menu();

	menu_main->QuitDialogCb();
}
ADD_COMMAND( menu_quit, UI_QuitDialog_f );
