#include <map>
#include <vector>
#include <cmath>
#include <climits>
#include <cctype>

#include "wl_def.h"
#include "wl_agent.h"
#include "wl_game.h"
#include "wl_play.h"
#include "textures/textures.h"
#include "id_ca.h"
#include "id_us.h"
#include "id_vh.h"
#include "scanner.h"
#include "w_wad.h"
#include "m_random.h"
#include "thingdef/thingdef.h"
#include "g_mapinfo.h"
#include "a_inventory.h"
#include "a_keys.h"
#include "wl_iwad.h"
#include "scanner.h"
#include <iostream>
#include <sstream>
#include <type_traits>
#include <functional>
#include <algorithm>
#include "statusbar.pb.h"

using namespace statusbar;

EXTERN_CVAR (Int, godmode)

/*
=============================================================================

							STATUS WINDOW STUFF

=============================================================================
*/

#define STATUSLINES     40

statusbar::GenericBar GenericBarConfig;

class RenderingContext
{
public:
	int32_t origin_x = 0;
	int32_t origin_y = 0;
	bool logical_not = false;
};

class GenericStatusBar : public DBaseStatusBar
{
public:
	GenericStatusBar() : facecount(0), mac(false) {}

	void DrawStatusBar();
	unsigned int GetHeight(bool top) { return top ? 0 : STATUSLINES+!mac; }
	void NewGame() { facecount = 0; }
	void RefreshBackground(bool noborder);
	void UpdateFace(int damage=0);
	void WeaponGrin();
	bool ShowWithoutKey() const;

private:
	static void LatchNumber (int x, int y, unsigned width, int32_t number, bool zerofill, bool cap=false);
	static void LatchString (int x, int y, unsigned width, const FString &str, const char *fontname = "HudFont");

	void StatusDrawFace(FTexture *pic);
	void DrawFace (void);

	void RenderNode (const ::statusbar::GenericBar_Node &node, RenderingContext context);
	void RenderDigits (const ::statusbar::GenericBar_Digits &digits, RenderingContext context);
	void RenderPic (const ::statusbar::GenericBar_Pic &pic, RenderingContext context);

	bool CheckHasKey (const ::statusbar::GenericBar_HasKey &has_key);

	bool CheckHasInventory (const ::statusbar::GenericBar_HasInventory &has_inventory);

	int facecount;
	bool mac;
};

template <typename T>
struct TypedFieldsInfo
{
	std::map<const char *, std::function<void(T)>> m;

	TypedFieldsInfo &add(const char *key, std::function<void(T)> fn)
	{
		m.insert(std::begin(m), std::make_pair(key, fn));
		return *this;
	}
};

int32_t ScanField(Scanner &sc, int32_t &value)
{
	sc.MustGetToken('=');
	sc.MustGetToken(TK_IntConst);
	sc.MustGetToken(';');
	value = sc->number;
	return value;
}

bool ScanField(Scanner &sc, bool &value)
{
	sc.MustGetToken('=');
	sc.MustGetToken(TK_BoolConst);
	sc.MustGetToken(';');
	value = sc->boolean;
	return value;
}

const char *ScanField(Scanner &sc, const char *&value)
{
	sc.MustGetToken('=');
	sc.MustGetToken(TK_StringConst);
	value = sc->str.GetChars();
	sc.MustGetToken(';');
	return value;
}

statusbar::GenericBar_Pic_GraphicSource
ScanField(Scanner &sc, GenericBar_Pic_GraphicSource &value)
{
	const char *string_value = "";
	ScanField(sc, string_value);
	if(!statusbar::GenericBar_Pic_GraphicSource_Parse(string_value, &value))
	{
		sc.ScriptMessage(Scanner::ERROR,
				"Unknown graphic_source '%s'.", sc->str.GetChars());
	}
	return value;
}

statusbar::GenericBar_Digits_ValueSource
ScanField(Scanner &sc, GenericBar_Digits_ValueSource &value)
{
	const char *string_value = "";
	ScanField(sc, string_value);
	if(!statusbar::GenericBar_Digits_ValueSource_Parse(string_value, &value))
	{
		sc.ScriptMessage(Scanner::ERROR,
				"Unknown value_source '%s'.", sc->str.GetChars());
	}
	return value;
}

statusbar::GenericBar_HasInventory_Criteria
ScanField(Scanner &sc, GenericBar_HasInventory_Criteria &value)
{
	const char *string_value = "";
	ScanField(sc, string_value);
	if(!statusbar::GenericBar_HasInventory_Criteria_Parse(string_value, &value))
	{
		sc.ScriptMessage(Scanner::ERROR,
				"Unknown value_source '%s'.", sc->str.GetChars());
	}
	return value;
}

std::function<const statusbar::GenericBar::Node *()> scan_child_node = nullptr;

statusbar::GenericBar::Node
ScanField(Scanner &sc, statusbar::GenericBar::Node &value)
{
	value.CopyFrom(*scan_child_node());
	return value;
}

template <typename T>
T GetFunctorTypeDefaultValue(const TypedFieldsInfo<T> &info)
{
	return T{};
}

void ScanTypedFields(Scanner &sc)
{
}

template <typename Info, typename ...Rest>
void ScanTypedFields(Scanner &sc, const Info &info, Rest&&... args)
{
	for (const auto &kv : info.m)
	{
		if(sc->str.CompareNoCase(kv.first) == 0)
		{
			auto value = GetFunctorTypeDefaultValue(info);
			ScanField(sc, value);
			kv.second(value);
			return;
		}
	}
	ScanTypedFields(sc, args...);
}

DBaseStatusBar *CreateStatusBar_Generic()
{
	using namespace std;

	int lumpnum = 0;
	int lastLump = 0;
	if((lumpnum = Wads.FindLump("SBARPROT", &lastLump)) == -1)
	{
		cerr << "Missing SBARPROT lump" << endl;
		return nullptr;
	}

	Scanner sc(lumpnum);

	using FieldHandlerMap = std::map<const char *,std::function<void()>>;
	auto scan_fields = [&](const FieldHandlerMap &field_handler_map, bool single_field = false) {
		while(single_field || sc.CheckToken(TK_Identifier))
		{
			if(single_field)
				sc.MustGetToken(TK_Identifier);
			bool not_found = true;
			for (auto kv : field_handler_map)
			{
				if(sc->str.CompareNoCase(kv.first) == 0)
				{
					kv.second();
					not_found = false;
					break;
				}
			}
			if(single_field)
			{
				if(not_found)
					sc.ScriptMessage(Scanner::ERROR,
							"Unknown field '%s'.", sc->str.GetChars());
				break;
			}
		}
	};

	auto scan_typed_fields = [&](auto... info) {
		while(sc.CheckToken(TK_Identifier))
		{
			ScanTypedFields(sc, info...);
		}
	};

	auto scan_digits = [&](statusbar::GenericBar_Digits *digits) {
		scan_typed_fields(
			TypedFieldsInfo<statusbar::GenericBar_Digits_ValueSource>{}
			.add("value_source", [&](auto value) {
				digits->set_value_source(value);
			}),
			TypedFieldsInfo<int32_t>{}
			.add("digits", [&](auto value) {
				digits->set_digits(value);
			}),
			TypedFieldsInfo<const char *>{}
			.add("class_name", [&](auto value) {
				digits->set_class_name(value);
			}));
	};

	auto scan_pic = [&](statusbar::GenericBar_Pic *pic) {
		scan_typed_fields(
			TypedFieldsInfo<statusbar::GenericBar_Pic_GraphicSource>{}
			.add("graphic_source", [&](auto value) {
				pic->set_graphic_source(value);
			}),

			TypedFieldsInfo<const char *>{}
			.add("texname", [&](auto value) {
				pic->set_texname(value);
			})
			.add("class_name", [&](auto value) {
				pic->set_class_name(value);
			}));
	};

	auto scan_origin = [&](statusbar::GenericBar::Node *node,
			statusbar::GenericBar_Origin *origin) {
		scan_typed_fields(
			TypedFieldsInfo<int32_t>{}
			.add("x", [&](auto value) {
				origin->set_x(value);
			})
			.add("y", [&](auto value) {
				origin->set_y(value);
			}),
			TypedFieldsInfo<statusbar::GenericBar::Node>{}
			.add("child", [&](statusbar::GenericBar::Node value) {
				node->add_child_nodes()->CopyFrom(value);
			}));
	};

	auto scan_has_inventory = [&](statusbar::GenericBar::Node *node,
			statusbar::GenericBar_HasInventory *has_inventory) {
		scan_typed_fields(
			TypedFieldsInfo<const char *>{}
			.add("class_name", [&](auto value) {
				has_inventory->set_class_name(value);
			}),
			TypedFieldsInfo<statusbar::GenericBar_HasInventory_Criteria>{}
			.add("criteria", [&](auto value) {
				has_inventory->set_criteria(value);
			}),
			TypedFieldsInfo<statusbar::GenericBar::Node>{}
			.add("child", [&](statusbar::GenericBar::Node value) {
				node->add_child_nodes()->CopyFrom(value);
			}));
	};

	auto scan_has_key = [&](statusbar::GenericBar::Node *node,
			statusbar::GenericBar_HasKey *has_key) {
		scan_typed_fields(
			TypedFieldsInfo<int32_t>{}
			.add("keynum", [&](auto value) {
				has_key->set_keynum(value);
			}),
			TypedFieldsInfo<statusbar::GenericBar::Node>{}
			.add("child", [&](statusbar::GenericBar::Node value) {
				node->add_child_nodes()->CopyFrom(value);
			}));
	};

	auto scan_has_ready_weapon = [&](statusbar::GenericBar::Node *node,
			statusbar::GenericBar_HasReadyWeapon *has_ready_weapon) {
		scan_typed_fields(
			TypedFieldsInfo<const char *>{}
			.add("class_name", [&](auto value) {
				has_ready_weapon->set_class_name(value);
			}),
			TypedFieldsInfo<statusbar::GenericBar::Node>{}
			.add("child", [&](statusbar::GenericBar::Node value) {
				node->add_child_nodes()->CopyFrom(value);
			}));
	};

	auto scan_logical_not = [&](statusbar::GenericBar::Node *node,
			statusbar::GenericBar_LogicalNot *logical_not) {
		scan_typed_fields(
			TypedFieldsInfo<statusbar::GenericBar::Node>{}
			.add("child", [&](statusbar::GenericBar::Node value) {
				node->add_child_nodes()->CopyFrom(value);
			}));
	};

	statusbar::Bar sbar;
	auto top = sbar.mutable_generic_bar()->mutable_top_node();

	using Node = statusbar::GenericBar_Node;
	std::map<int, Node> nodes;

	std::vector<std::pair<int, int>> links;

	int running_node_id = 999999; // unspecified node numbers begin at 1 million

	auto scan_child_nodes = [&](bool single_node = false) {
		int last_node_id = 0;

		auto node_enclosure = [&](auto fn) {
			return [&sc, &nodes, &last_node_id, &running_node_id, fn] {
				if(sc.CheckToken(TK_IntConst))
				{
					last_node_id = sc->number;
				}
				else
					last_node_id = ++running_node_id;
				sc.MustGetToken('{');
				auto &node = nodes[last_node_id];
				fn(node);
				sc.MustGetToken('}');
			};
		};

		scan_fields({
			{"digits",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_DIGITS);
				scan_digits(thisnode.mutable_digits());
			})},
			{"origin",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_ORIGIN);
				scan_origin(&thisnode, thisnode.mutable_origin());
			})},
			{"pic",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_PIC);
				scan_pic(thisnode.mutable_pic());
			})},
			{"has_inventory",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_HAS_INVENTORY);
				scan_has_inventory(&thisnode, thisnode.mutable_has_inventory());
			})},
			{"has_key",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_HAS_KEY);
				scan_has_key(&thisnode, thisnode.mutable_has_key());
			})},
			{"has_ready_weapon",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_HAS_READY_WEAPON);
				scan_has_ready_weapon(&thisnode, thisnode.mutable_has_ready_weapon());
			})},
			{"logical_not",
			node_enclosure([&](Node &thisnode){
				thisnode.set_type(statusbar::GenericBar_Node_Type::GenericBar_Node_Type_LOGICAL_NOT);
				scan_logical_not(&thisnode, thisnode.mutable_logical_not());
			})},
		}, single_node);

		return &nodes.find(last_node_id)->second;
	};

	scan_child_node = [&] { return scan_child_nodes(true); };

	scan_child_nodes();

	int top_child_id = 0;
	int top_child_count = 0;

	if(nodes.find(1) != std::end(nodes))
	{
		top_child_id = 1;
		top_child_count = 1;
	}

	if(top_child_count == 0)
	{
		sc.ScriptMessage(Scanner::ERROR, "Outermost node was not numbered with 1");
		return nullptr;
	}

	auto top_node = nodes.find(1)->second;

	//std::cout << top_node.DebugString() << std::endl;
	sbar.set_type(statusbar::Bar::Type::Bar_Type_GENERIC);
	sbar.mutable_generic_bar()->mutable_top_node()->CopyFrom(top_node);

	// now get other attributes of generic bar
	sc.Rewind();

	scan_typed_fields(
		TypedFieldsInfo<bool>{}
		.add("show_without_key", [&](bool value) {
			sbar.mutable_generic_bar()->set_show_without_key(value);
		}));

#ifdef READ_PROTO_BINARY
	FMemLump lump = Wads.ReadLump(lumpnum);
	if(!lump.GetMem() || lump.GetSize() <= 1)
	{
		cerr << "Unexpected SBARPROT lump memory pointer" << endl;
		return nullptr;
	}

	std::stringstream input;
	input.rdbuf()->sputn(reinterpret_cast<const char *>(lump.GetMem()), lump.GetSize()-1);

	statusbar::Bar sbar;
	if (!sbar.ParseFromIstream(&input))
	{
		cerr << "Failed to parse SBARPROT lump data." << endl;
		return nullptr;
    }
#endif

	if(sbar.type() == statusbar::Bar::Type::Bar_Type_GENERIC && sbar.has_generic_bar())
	{
		cout << "Found generic statusbar." << endl;
		GenericBarConfig = sbar.generic_bar();
	}
	else
		return nullptr;

	return new GenericStatusBar();
}

/*
==================
=
= StatusDrawFace
=
==================
*/

void GenericStatusBar::StatusDrawFace(FTexture *pic)
{
	//VWB_DrawGraphic(pic, StatusBarConfig.mugshot().x(), 200-(STATUSLINES-StatusBarConfig.mugshot().y()));
}

/*
==================
=
= DrawFace
=
==================
*/

void GenericStatusBar::DrawFace (void)
{
	if(viewsize == 21 && ingame) return;

	if(!gamestate.faceframe.isValid())
	{
		facecount = 0;
		UpdateFace();
	}

	if (players[ConsolePlayer].health)
		StatusDrawFace(TexMan(gamestate.faceframe));
	else
	{
		// TODO: Make this work based on damage types.
		// It gets uglier now that we can blame the source of a projectile we
		// have to check the class that fired it which is just wrong. One of
		// these days I'll get damage types in!
		static const ClassDef *schabbs = ClassDef::FindClass("Schabbs");
		if (players[ConsolePlayer].killerobj && players[ConsolePlayer].killerobj->IsKindOf(schabbs))
			StatusDrawFace(TexMan("STFMUT0"));
		else
			StatusDrawFace(TexMan("STFDEAD0"));
	}
}

/*
===============
=
= UpdateFace
=
= Calls draw face if time to change
=
===============
*/

void GenericStatusBar::WeaponGrin ()
{
	static FTextureID grin = TexMan.CheckForTexture("STFEVL0", FTexture::TEX_Any);
	gamestate.faceframe = grin;
	facecount = 140;
}

void GenericStatusBar::UpdateFace (int damage)
{
	static int oldDamageLevel = 0;
	static bool noGodFace = false;
	static FTextureID godmodeFace[3] = { TexMan.CheckForTexture("STFGOD0", FTexture::TEX_Any), TexMan.CheckForTexture("STFGOD1", FTexture::TEX_Any), TexMan.CheckForTexture("STFGOD2", FTexture::TEX_Any) };
	static FTextureID waitFace[2] = { TexMan.CheckForTexture("STFWAIT0", FTexture::TEX_Any), TexMan.CheckForTexture("STFWAIT1", FTexture::TEX_Any) };
	static FTextureID animations[7][3] =
	{
		{ TexMan.CheckForTexture("STFST00", FTexture::TEX_Any), TexMan.CheckForTexture("STFST01", FTexture::TEX_Any), TexMan.CheckForTexture("STFST02", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST10", FTexture::TEX_Any), TexMan.CheckForTexture("STFST11", FTexture::TEX_Any), TexMan.CheckForTexture("STFST12", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST20", FTexture::TEX_Any), TexMan.CheckForTexture("STFST21", FTexture::TEX_Any), TexMan.CheckForTexture("STFST22", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST30", FTexture::TEX_Any), TexMan.CheckForTexture("STFST31", FTexture::TEX_Any), TexMan.CheckForTexture("STFST32", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST40", FTexture::TEX_Any), TexMan.CheckForTexture("STFST41", FTexture::TEX_Any), TexMan.CheckForTexture("STFST42", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST50", FTexture::TEX_Any), TexMan.CheckForTexture("STFST51", FTexture::TEX_Any), TexMan.CheckForTexture("STFST52", FTexture::TEX_Any) },
		{ TexMan.CheckForTexture("STFST60", FTexture::TEX_Any), TexMan.CheckForTexture("STFST61", FTexture::TEX_Any), TexMan.CheckForTexture("STFST62", FTexture::TEX_Any) },
	};
	static unsigned int faceAmimSet = animations[0][2].isValid() ? 3 : 2;
	static bool macDamage = !animations[2][0].isValid();

	const int maxHealth = players[ConsolePlayer].mo ? players[ConsolePlayer].mo->maxhealth : 100;
	const int damageLevel = macDamage ? (players[ConsolePlayer].health > (maxHealth>>2) ? 0 : 1)
		: MIN(6, players[ConsolePlayer].health > maxHealth ? 0 : (maxHealth-players[ConsolePlayer].health)/(maxHealth/6));
	if(damage)
	{
		static FTextureID ouchFace = TexMan.CheckForTexture("STFOUCH0", FTexture::TEX_Any);
		if(ouchFace.isValid() && damage > 30 && players[ConsolePlayer].health != 0)
		{
			gamestate.faceframe = ouchFace;
			facecount = 17;
		}
		else
		{
			// Update the face only if we've changed damage levels.
			if(damageLevel == oldDamageLevel)
				return;
			facecount = 0;
		}
	}
	oldDamageLevel = damageLevel;

	// OK Wolf apparently did something more along the lines of ++facecount > M_Random()
	// This doesn't seem to work as well with the new random generator, so lets take a different approach.
	if (--facecount <= 0)
	{
		facecount = ((M_Random()>>3)|0xF);

		if (funnyticount > 301 * 70)
		{
			funnyticount = 0;
			FTextureID pickedID = waitFace[M_Random() & 1];
			if(pickedID.isValid())
			{
				gamestate.faceframe = pickedID;
				facecount = 17;
				return;
			}
		}

		unsigned int facePick = M_Random()%faceAmimSet;

		if(godmode && !noGodFace)
		{
			gamestate.faceframe = godmodeFace[facePick];

			if(!gamestate.faceframe.isValid())
			{
				if(!godmodeFace[0].isValid())
					noGodFace = true;
				godmodeFace[1] = godmodeFace[2] = godmodeFace[0];
			}
			else
				return;
		}

		if(players[ConsolePlayer].mo)
			gamestate.faceframe = animations[damageLevel][facePick];
		else
			gamestate.faceframe = animations[0][0];
	}
}

/*
===============
=
= ShowWithoutKey
=
= Indicates status on whether key is required to show status bar while viewsize
= is at its maximum.
=
===============
*/

bool GenericStatusBar::ShowWithoutKey() const
{
	return GenericBarConfig.show_without_key();
}

/*
===============
=
= LatchNumber
=
= right justifies and pads with blanks
=
===============
*/

void GenericStatusBar::LatchNumber (int x, int y, unsigned width, int32_t number, bool zerofill, bool cap)
{
	FString str;
	if(zerofill)
		str.Format("%0*d", width, number);
	else
		str.Format("%*d", width, number);
	if(str.Len() > width && cap)
	{
		int maxval = width <= 9 ? (int) ceil(pow(10., (int)width))-1 : INT_MAX;
		str.Format("%d", maxval);
	}

	LatchString(x, y, width, str);
}

void GenericStatusBar::LatchString (int x, int y, unsigned width, const FString &str, const char *fontname)
{
	FFont *HudFont = V_GetFont(fontname);
	// static FFont *HudFont = NULL;
	// if(!HudFont)
	// {
	// 	HudFont = V_GetFont("HudFont");
	// }

	//y = 200-(STATUSLINES-y);// + HudFont->GetHeight();

	int cwidth;
	FRemapTable *remap = HudFont->GetColorTranslation(CR_UNTRANSLATED);
	for(unsigned int i = MAX<int>(0, (int)(str.Len()-width));i < str.Len();++i)
	{
		VWB_DrawGraphic(HudFont->GetChar(str[i], &cwidth), x, y, MENU_NONE, remap);
		x += cwidth;
	}
}

//===========================================================================

void GenericStatusBar::RefreshBackground(bool noborder)
{
	DBaseStatusBar::RefreshBackground(noborder);

	if(viewsize == 21 && ingame)
		return;

	VWB_DrawGraphic(TexMan("STBACK"), 0, 160);
}

void GenericStatusBar::DrawStatusBar()
{
	if(viewsize == 21 && ingame)
		return;

	RenderingContext context;
	RenderNode(GenericBarConfig.top_node(), context);
}

void GenericStatusBar::RenderNode (const ::statusbar::GenericBar_Node &node,
		RenderingContext context)
{
	using namespace statusbar;

	switch(node.type())
	{
		case GenericBar_Node_Type_DIGITS:
			RenderDigits (node.digits(), context);
			break;
		case GenericBar_Node_Type_PIC:
			RenderPic (node.pic(), context);
			break;
		case GenericBar_Node_Type_ORIGIN:
			context.origin_x += node.origin().x();
			context.origin_y += node.origin().y();
			break;
		case GenericBar_Node_Type_HAS_INVENTORY:
			if(context.logical_not != !CheckHasInventory(node.has_inventory()))
				return;
			break;
		case GenericBar_Node_Type_HAS_KEY:
			if(context.logical_not != !CheckHasKey(node.has_key()))
				return;
			break;
		case GenericBar_Node_Type_HAS_READY_WEAPON:
			break;
		case GenericBar_Node_Type_LOGICAL_NOT:
			context.logical_not = !context.logical_not;
			break;
		default:
			break;
	}

	for(auto child_node : node.child_nodes())
	{
		RenderNode(child_node, context);
	}
}

void GenericStatusBar::RenderDigits (const ::statusbar::GenericBar_Digits &digits,
		RenderingContext context)
{
	int32_t amount = 0;

	switch(digits.value_source())
	{
		case GenericBar_Digits_ValueSource_AMMO_PRIMARY:
			if(!players[ConsolePlayer].ReadyWeapon || !players[ConsolePlayer].ReadyWeapon->ammo[AWeapon::PrimaryFire])
				break;
			amount = players[ConsolePlayer].ReadyWeapon->ammo[AWeapon::PrimaryFire]->amount;
			break;
		case GenericBar_Digits_ValueSource_AMMO_SECONDARY:
			if(!players[ConsolePlayer].ReadyWeapon || !players[ConsolePlayer].ReadyWeapon->ammo[AWeapon::AltFire])
				break;
			amount = players[ConsolePlayer].ReadyWeapon->ammo[AWeapon::AltFire]->amount;
			break;
		case GenericBar_Digits_ValueSource_HEALTH:
			amount = players[ConsolePlayer].health;
			break;
		case GenericBar_Digits_ValueSource_FLOOR_NUMBER:
			{
				FString str;
				str.Format("%*s", digits.digits(), levelInfo->FloorNumber.GetChars());
				LatchString (context.origin_x,context.origin_y,digits.digits(),str);
				return;
			}
			break;
		case GenericBar_Digits_ValueSource_LIVES:
			if(gamestate.difficulty->LivesCount < 0)
				return;
			amount = players[ConsolePlayer].lives;
			break;
		case GenericBar_Digits_ValueSource_SCORE:
			amount = players[ConsolePlayer].score;
			break;
		case GenericBar_Digits_ValueSource_INVENTORY:
			{
				if(!digits.has_class_name() || !players[ConsolePlayer].mo)
					break;

				auto cls = ClassDef::FindClassTentative(digits.class_name().c_str(),
						NATIVE_CLASS(Actor));
				if(!cls)
					break;
				auto inv = players[ConsolePlayer].mo->FindInventory(cls);
				if(!inv)
					break;

				amount = inv->amount;
			}
			break;
		case GenericBar_Digits_ValueSource_MINUTES:
			{
				FString str;
				unsigned int m = clamp<unsigned int>((gamestate.TimeCount / TICRATE) / 60, 0, 99);

				str.Format("%0*i", digits.digits(), m);
				LatchString (context.origin_x,context.origin_y,digits.digits(),str, "TimerFont");
				return;
			}
			break;
		case GenericBar_Digits_ValueSource_SECONDS:
			{
				FString str;
				unsigned int m = clamp<unsigned int>((gamestate.TimeCount / TICRATE) / 60, 0, 99);
				unsigned int s;

				if(m < 99)
					s = (gamestate.TimeCount / TICRATE) % 60;
				else
					s = clamp<unsigned int>((gamestate.TimeCount / TICRATE) - (3600*9 + 60*99), 0, 99);

				str.Format("%0*i", digits.digits(), s);
				LatchString (context.origin_x,context.origin_y,digits.digits(),str, "TimerFont");
				return;
			}
			break;
		default:
			return;
	}

	LatchNumber (context.origin_x,context.origin_y,digits.digits(),amount,mac,true);
}

void GenericStatusBar::RenderPic (const ::statusbar::GenericBar_Pic &pic,
		RenderingContext context)
{
	FTextureID texId = TexMan.GetTexture(NULL, FTexture::TEX_Null);

	switch(pic.graphic_source())
	{
		case GenericBar_Pic_GraphicSource_TEXNAME:
			if(!pic.has_texname())
				break;
			texId = TexMan.GetTexture(pic.texname().c_str(), FTexture::TEX_MiscPatch);
			break;
		case GenericBar_Pic_GraphicSource_WEAPON_ICON:
			if(players[ConsolePlayer].ReadyWeapon == NULL ||
					players[ConsolePlayer].ReadyWeapon->icon.isNull())
				break;
			texId = players[ConsolePlayer].ReadyWeapon->icon;
			break;
		case GenericBar_Pic_GraphicSource_INVENTORY_ICON:
			{
				if(!pic.has_class_name())
					break;

				auto cls = ClassDef::FindClassTentative(pic.class_name().c_str(), NATIVE_CLASS(Actor));
				if(!cls)
					break;
				auto inv = players[ConsolePlayer].mo->FindInventory(cls);
				if(!inv)
					break;

				texId = inv->icon;
			}
			break;
		case GenericBar_Pic_GraphicSource_FACE_ICON:
			{
				if(!gamestate.faceframe.isValid())
				{
					facecount = 0;
					UpdateFace();
				}

				if (players[ConsolePlayer].health)
					texId = gamestate.faceframe;
				else
				{
					// TODO: Make this work based on damage types.  It gets
					// uglier now that we can blame the source of a projectile
					// we have to check the class that fired it which is just
					// wrong. One of these days I'll get damage types in!
					static const ClassDef *schabbs = ClassDef::FindClass("Schabbs");
					if (players[ConsolePlayer].killerobj && players[ConsolePlayer].killerobj->IsKindOf(schabbs))
						texId = TexMan.GetTexture("STFMUT0", FTexture::TEX_MiscPatch);
					else
						texId = TexMan.GetTexture("STFDEAD0", FTexture::TEX_MiscPatch);
				}
			}
			break;
		default:
			return;
	}

	if(texId.isNull())
		return;

	VWB_DrawGraphic(TexMan(texId), context.origin_x, context.origin_y);
}

bool GenericStatusBar::CheckHasKey(const ::statusbar::GenericBar_HasKey &has_key)
{
	// Find key in inventory
	if(players[ConsolePlayer].mo)
	{
		for(AInventory *item = players[ConsolePlayer].mo->inventory;item != NULL;item = item->inventory)
		{
			if(item->IsKindOf(NATIVE_CLASS(Key)))
			{
				unsigned int slot = static_cast<AKey *>(item)->KeyNumber;
				if(static_cast<unsigned int>(has_key.keynum() + 1) == slot)
					return true;
			}
		}
	}
	return false;
}

bool GenericStatusBar::CheckHasInventory(const ::statusbar::GenericBar_HasInventory &has_inventory)
{
	// Find item in inventory
	if(players[ConsolePlayer].mo)
	{
		auto cls = ClassDef::FindClassTentative(has_inventory.class_name().c_str(), NATIVE_CLASS(Actor));
		if(!cls)
			return false;

		auto inv = players[ConsolePlayer].mo->FindInventory(cls);
		if(!inv)
			return false;

		if(has_inventory.criteria() == GenericBar_HasInventory_Criteria_AMOUNT_NONZERO && inv->amount == 0)
			return false;

		return true;
	}
	return false;
}
