#include "stdafx.h"
#include "libgame/grid.h"
#include "constants.h"
#include "utils.h"
#include "config.h"
#include "shop.h"
#include "desc.h"
#include "desc_manager.h"
#include "char.h"
#include "char_manager.h"
#include "item.h"
#include "item_manager.h"
#include "buffer_manager.h"
#include "packet_structs.h"
#include "log.h"
#include "db.h"
#include "questmanager.h"
#include "mob_manager.h"
#include "locale_service.h"
#include "desc_client.h"
#include "shop_manager.h"
#include "group_text_parse_tree.h"
#include "SalePrice.h"
#include "shopEx.h"
#include "shop_manager.h"
#include <cctype>
#include "ProgressionSystem.h"
#include <sstream>
#include <set>

namespace {
struct SaleRow { int cell,count; DWORD id,price; };
struct SaleQuote { DWORD token,expires,owner; std::vector<SaleRow> rows; long long total,gross; bool remote; };
std::unordered_map<DWORD,SaleQuote> saleQuotes;
// A chat command is cut at 256 characters, which is fewer than 25 selected stacks need, so the client sends the selection in short pieces.
struct SaleEntry { int cell; DWORD vnum; int count; };
struct SaleDraft { DWORD expires; std::vector<SaleEntry> rows; };
std::unordered_map<DWORD,SaleDraft> saleDrafts;
// "cell:vnum:count,cell:vnum:count,...;" The closing ';' proves the piece arrived whole.
bool ParseSaleEntries(std::string text,std::vector<SaleEntry>& out) {
    if(text.empty() || text.back()!=';')return false;
    text.pop_back();std::replace(text.begin(),text.end(),',',' ');std::istringstream values(text);std::string entry;
    while(values>>entry) {
        std::replace(entry.begin(),entry.end(),':',' ');std::istringstream fields(entry);SaleEntry row{};
        if(!(fields>>row.cell>>row.vnum>>row.count) || !fields.eof())return false;
        out.push_back(row);
    }
    return true;
}
DWORD saleSerial=0;
bool CanSell(LPCHARACTER ch) {
    auto* owner=ch?ch->GetShopOwner():nullptr;
    return ch && ch->GetShop() && !ch->GetShop()->IsPCShop() && owner && !owner->IsPC()
        && ch->GetMapIndex()==owner->GetMapIndex() && !ch->IsDead() && !ch->IsStun()
        && ch->CanHandleItem() && !ch->GetExchange() && !ch->GetMyShop() && !ch->IsCubeOpen() && !ch->IsOpenSafebox()
        && DISTANCE_APPROX(ch->GetX()-owner->GetX(),ch->GetY()-owner->GetY())<=2000;
}
// A sale from anywhere: no NPC shop is open (selling there pays more), and nothing else may be holding the inventory.
bool CanSellRemote(LPCHARACTER ch) {
    return ch && ch->IsPC() && !ch->GetShop() && !ch->GetShopOwner() && !ch->IsDead() && !ch->IsStun() && !ch->IsObserverMode()
        && ch->CanHandleItem() && !ch->GetExchange() && !ch->GetMyShop() && !ch->IsCubeOpen() && !ch->IsOpenSafebox();
}
bool Sellable(LPITEM item) {
    return item && !item->IsEquipped() && !item->isLocked() && !item->IsExchanging()
        && !IS_SET(item->GetAntiFlag(),ITEM_ANTIFLAG_SELL);
}
void SaleResult(LPCHARACTER ch,bool ok,const std::string& message) {
    static const char* hex="0123456789abcdef"; std::string encoded;
    for(unsigned char c:message) { encoded+=hex[c>>4];encoded+=hex[c&15]; }
    ch->ChatPacket(CHAT_TYPE_COMMAND,"SellBatchResult %d %s",ok?1:0,encoded.c_str());
}
}

namespace {
// The same bookkeeping as CShopManager::Sell, without an open NPC shop; `price` is what the player receives after the commission.
void SellRemote(LPCHARACTER ch,LPITEM item,int count,DWORD price) {
    sys_log(0,"SHOP: REMOTE SELL: %s item name: %s(x%d):%u price: %u",ch->GetName(),item->GetName(),count,item->GetID(),price);
    DBManager::instance().SendMoneyLog(MONEY_LOG_SHOP,item->GetVnum(),price);
    if(count==static_cast<int>(item->GetCount()))ITEM_MANAGER::instance().RemoveItem(item,"SELL");
    else item->SetCount(item->GetCount()-count);
    ch->PointChange(POINT_GOLD,price,false);
}
}

DWORD CShopManager::SellPrice(LPCHARACTER ch,LPITEM item,int count) {
    const long long base=sale_price::Base(item->GetShopBuyPrice(),IS_SET(item->GetFlag(),ITEM_FLAG_COUNT_PER_1GOLD),count);
    // Only cap the bonuses: never lower the original game's sale price.
    long long ceiling=GOLD_MAX;
    for(const auto& entry:m_map_pkShopByNPCVnum) ceiling=std::min(ceiling,entry.second->ResaleCeiling(item->GetVnum(),count));
    return static_cast<DWORD>(sale_price::Final(base,progression::Percent(ch,progression::YANG),ceiling,GOLD_MAX));
}

void CShopManager::MultiSell(LPCHARACTER ch,const char* argument,bool remote) {
    if(!ch)return;
    if(remote ? !CanSellRemote(ch) : !CanSell(ch)) {
        saleQuotes.erase(ch->GetPlayerID());
        SaleResult(ch,false,remote ? (ch->GetShop() ? "Ya tienes una tienda abierta: vende allí, sin comisión." : "Cierra las ventanas de comercio y el almacén para vender a distancia.") : "Abre una tienda NPC y acércate al vendedor.");
        return;
    }
    std::istringstream input(argument?argument:"");std::string action;input>>action;
    // What the player receives for one stack: the NPC price, less the commission when selling from anywhere.
    const auto payout=[&](LPITEM item,int count)->DWORD {const DWORD full=SellPrice(ch,item,count);return remote?static_cast<DWORD>(sale_price::Remote(full)):full;};
    if(action=="begin") {saleDrafts[ch->GetPlayerID()]={get_dword_time()+30000,{}};return;}
    if(action=="add") {
        auto draft=saleDrafts.find(ch->GetPlayerID());std::string piece;input>>piece;
        if(draft==saleDrafts.end() || static_cast<int>(get_dword_time()-draft->second.expires)>=0) {saleDrafts.erase(ch->GetPlayerID());SaleResult(ch,false,"La selección caducó. Vuelve a marcar los objetos.");return;}
        if(!ParseSaleEntries(piece,draft->second.rows) || draft->second.rows.size()>45) {saleDrafts.erase(draft);SaleResult(ch,false,"La selección está incompleta. Revisa la venta otra vez.");return;}
        return;
    }
    if(action=="quote") {
        saleQuotes.erase(ch->GetPlayerID());
        for(auto it=saleQuotes.begin();it!=saleQuotes.end();) {
            if(static_cast<int>(get_dword_time()-it->second.expires)>=0)it=saleQuotes.erase(it);else ++it;
        }
        std::vector<SaleEntry> rows;
        auto draft=saleDrafts.find(ch->GetPlayerID());
        if(draft!=saleDrafts.end() && static_cast<int>(get_dword_time()-draft->second.expires)<0)rows=draft->second.rows;
        saleDrafts.erase(ch->GetPlayerID());
        if(rows.empty()) {   // older clients send the whole list in one message
            std::string cells;input>>cells;if(!cells.empty() && cells.back()!=';')cells+=';';
            if(!cells.empty() && !ParseSaleEntries(cells,rows)) { SaleResult(ch,false,"La selección está incompleta. Revisa la venta otra vez.");return; }
        }
        SaleQuote quote{};quote.token=++saleSerial;quote.expires=get_dword_time()+30000;quote.owner=remote?0:ch->GetShopOwner()->GetVID();quote.remote=remote;
        std::set<int> unique;int units=0;
        for(const SaleEntry& row:rows) {
            const int cell=row.cell;
            if(cell<0 || cell>=INVENTORY_MAX_NUM || !unique.insert(cell).second || unique.size()>45) { SaleResult(ch,false,"Selección no válida. Elige hasta 45 pilas (una página).");return; }
            auto* item=ch->GetInventoryItem(cell);
            if(!Sellable(item) || item->GetVnum()!=row.vnum || static_cast<int>(item->GetCount())!=row.count || row.count>255) { SaleResult(ch,false,"Un objeto cambió o no puede venderse. Revisa la selección.");return; }
            const int count=item->GetCount();const DWORD price=payout(item,count);
            quote.rows.push_back({cell,count,item->GetID(),price});quote.total+=price;quote.gross+=SellPrice(ch,item,count);units+=count;
        }
        if(quote.rows.empty()) { SaleResult(ch,false,"Selecciona objetos válidos.");return; }
        if(ch->GetGold()+quote.total>=GOLD_MAX) { SaleResult(ch,false,"La venta superaría tu límite de Yang. Selecciona menos objetos.");return; }
        saleQuotes[ch->GetPlayerID()]=quote;
        ch->ChatPacket(CHAT_TYPE_COMMAND,"SellBatchPreview %u %u %d %lld %d",quote.token,static_cast<unsigned>(quote.rows.size()),units,quote.total,progression::Percent(ch,progression::YANG));
    } else if(action=="confirm") {
        DWORD token=0;input>>token;auto it=saleQuotes.find(ch->GetPlayerID());
        if(it==saleQuotes.end() || token!=it->second.token) { SaleResult(ch,false,"La confirmación ya no es válida. Revisa la venta otra vez.");return; }
        SaleQuote quote=it->second;saleQuotes.erase(it);
        if(quote.remote!=remote || static_cast<int>(get_dword_time()-quote.expires)>=0 || (!remote && quote.owner!=ch->GetShopOwner()->GetVID())) { SaleResult(ch,false,"La oferta caducó. Revisa la venta otra vez.");return; }
        if(ch->GetGold()+quote.total>=GOLD_MAX) { SaleResult(ch,false,"No tienes espacio para más Yang.");return; }
        for(const auto& row:quote.rows) {
            auto* item=ch->GetInventoryItem(row.cell);
            if(!Sellable(item) || item->GetID()!=row.id || item->GetCount()!=row.count || payout(item,row.count)!=row.price) { SaleResult(ch,false,"El inventario o el bono cambió. No se vendió ningún objeto.");return; }
        }
        if(remote) {
            for(const auto& row:quote.rows) SellRemote(ch,ch->GetInventoryItem(row.cell),row.count,row.price);
            ch->Save();
            SaleResult(ch,true,"Venta a distancia completada: +"+std::to_string(quote.total)+" Yang (comisión del "+std::to_string(sale_price::REMOTE_COMMISSION_PERCENT)+" %: "+std::to_string(quote.gross-quote.total)+" Yang).");
            return;
        }
        for(const auto& row:quote.rows) Sell(ch,static_cast<BYTE>(row.cell),static_cast<BYTE>(row.count));
        ch->Save();SaleResult(ch,true,"Venta completada: +"+std::to_string(quote.total)+" Yang.");
    }
}

CShopManager::CShopManager()
{
}

CShopManager::~CShopManager()
{
	Destroy();
}

bool CShopManager::Initialize(TShopTable * table, int size)
{
	if (!m_map_pkShop.empty())
		return false;

	int i; 

	for (i = 0; i < size; ++i, ++table)
	{
		LPSHOP shop = M2_NEW CShop;

		if (!shop->Create(table->dwVnum, table->dwNPCVnum, table->items))
		{
			M2_DELETE(shop);
			continue;
		}

		m_map_pkShop.insert(TShopMap::value_type(table->dwVnum, shop));
		m_map_pkShopByNPCVnum.insert(TShopMap::value_type(table->dwNPCVnum, shop));
	}
	char szShopTableExFileName[256];

	snprintf(szShopTableExFileName, sizeof(szShopTableExFileName),
		"%s/shop_table_ex.txt", LocaleService_GetBasePath().c_str());

	return ReadShopTableEx(szShopTableExFileName);
}

void CShopManager::Destroy()
{
	TShopMap::iterator it = m_map_pkShop.begin();

	while (it != m_map_pkShop.end())
	{
		M2_DELETE(it->second);
		++it;
	}

	m_map_pkShop.clear();
}

LPSHOP CShopManager::Get(DWORD dwVnum)
{
	TShopMap::const_iterator it = m_map_pkShop.find(dwVnum);

	if (it == m_map_pkShop.end())
		return NULL;

	return (it->second);
}

LPSHOP CShopManager::GetByNPCVnum(DWORD dwVnum)
{
	TShopMap::const_iterator it = m_map_pkShopByNPCVnum.find(dwVnum);

	if (it == m_map_pkShopByNPCVnum.end())
		return NULL;

	return (it->second);
}

/*
 * 인터페이스 함수들
 */

// 상점 거래를 시작
bool CShopManager::StartShopping(LPCHARACTER pkChr, LPCHARACTER pkChrShopKeeper, int iShopVnum)
{
	if (pkChr->GetShopOwner() == pkChrShopKeeper)
		return false;
	// this method is only for NPC
	if (pkChrShopKeeper->IsPC())
		return false;

	//PREVENT_TRADE_WINDOW
	if (pkChr->IsOpenSafebox() || pkChr->GetExchange() || pkChr->GetMyShop() || pkChr->IsCubeOpen())
	{
		pkChr->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("다른 거래창이 열린상태에서는 상점거래를 할수 가 없습니다."));
		return false;
	}
	//END_PREVENT_TRADE_WINDOW

	long distance = DISTANCE_APPROX(pkChr->GetX() - pkChrShopKeeper->GetX(), pkChr->GetY() - pkChrShopKeeper->GetY());

	if (distance >= SHOP_MAX_DISTANCE)
	{
		sys_log(1, "SHOP: TOO_FAR: %s distance %d", pkChr->GetName(), distance);
		return false;
	}

	LPSHOP pkShop;

	if (iShopVnum)
		pkShop = Get(iShopVnum);
	else
		pkShop = GetByNPCVnum(pkChrShopKeeper->GetRaceNum());

	if (!pkShop)
	{
		sys_log(1, "SHOP: NO SHOP");
		return false;
	}

	bool bOtherEmpire = false;

	if (pkChr->GetEmpire() != pkChrShopKeeper->GetEmpire())
		bOtherEmpire = true;

	pkShop->AddGuest(pkChr, pkChrShopKeeper->GetVID(), bOtherEmpire);
	pkChr->SetShopOwner(pkChrShopKeeper);
	sys_log(0, "SHOP: START: %s", pkChr->GetName());
	return true;
}

LPSHOP CShopManager::FindPCShop(DWORD dwVID)
{
	TShopMap::iterator it = m_map_pkShopByPC.find(dwVID);

	if (it == m_map_pkShopByPC.end())
		return NULL;

	return it->second;
}

LPSHOP CShopManager::CreatePCShop(LPCHARACTER ch, TShopItemTable * pTable, BYTE bItemCount)
{
	if (FindPCShop(ch->GetVID()))
		return NULL;

	LPSHOP pkShop = M2_NEW CShop;
	pkShop->SetPCShop(ch);
	pkShop->SetShopItems(pTable, bItemCount);

	m_map_pkShopByPC.insert(TShopMap::value_type(ch->GetVID(), pkShop));
	return pkShop;
}

void CShopManager::DestroyPCShop(LPCHARACTER ch)
{
	LPSHOP pkShop = FindPCShop(ch->GetVID());

	if (!pkShop)
		return;

	//PREVENT_ITEM_COPY;
	ch->SetMyShopTime();
	//END_PREVENT_ITEM_COPY
	
	m_map_pkShopByPC.erase(ch->GetVID());
	M2_DELETE(pkShop);
}

// 상점 거래를 종료
void CShopManager::StopShopping(LPCHARACTER ch)
{
	LPSHOP shop;

	if (!(shop = ch->GetShop()))
		return;

	//PREVENT_ITEM_COPY;
	ch->SetMyShopTime();
	//END_PREVENT_ITEM_COPY
	
	shop->RemoveGuest(ch);
	sys_log(0, "SHOP: END: %s", ch->GetName());
}

// 아이템 구입
void CShopManager::Buy(LPCHARACTER ch, BYTE pos)
{
	if (!ch->GetShop())
		return;

	if (!ch->GetShopOwner())
		return;

	if (DISTANCE_APPROX(ch->GetX() - ch->GetShopOwner()->GetX(), ch->GetY() - ch->GetShopOwner()->GetY()) > 2000)
	{
		ch->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("상점과의 거리가 너무 멀어 물건을 살 수 없습니다."));
		return;
	}

	CShop* pkShop = ch->GetShop();

	if (!pkShop->IsPCShop())
	{
		//if (pkShop->GetVnum() == 0)
		//	return;
		//const CMob* pkMob = CMobManager::instance().Get(pkShop->GetNPCVnum());
		//if (!pkMob)
		//	return;

		//if (pkMob->m_table.bType != CHAR_TYPE_NPC)
		//{
		//	return;
		//}
	}
	else
	{
	}

	//PREVENT_ITEM_COPY
	ch->SetMyShopTime();
	//END_PREVENT_ITEM_COPY

	int ret = pkShop->Buy(ch, pos);

	if (ShopSub::GC::OK != ret) // 문제가 있었으면 보낸다.
	{
		TPacketGCShop pack;

		pack.header	= GC::SHOP;
		pack.subheader	= ret;
		pack.length	= sizeof(TPacketGCShop);

		ch->GetDesc()->Packet(&pack, sizeof(pack));
	}
}

void CShopManager::Sell(LPCHARACTER ch, WORD bCell, BYTE bCount)
{
	if (!ch->GetShop())
		return;

	if (!ch->GetShopOwner())
		return;

	if (!CanSell(ch))
		return;

	if (ch->GetShop()->IsPCShop())
		return;

	if (DISTANCE_APPROX(ch->GetX()-ch->GetShopOwner()->GetX(), ch->GetY()-ch->GetShopOwner()->GetY())>2000)
	{
		ch->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("상점과의 거리가 너무 멀어 물건을 팔 수 없습니다."));
		return;
	}
	
	LPITEM item = ch->GetInventoryItem(bCell);

	if (!item)
		return;

	if (item->IsEquipped() == true)
	{
		ch->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("장비중인 아이템은 개인상점에서 판매할 수 없습니다."));
		return;
	}

	if (true == item->isLocked() || item->IsExchanging())
	{
		return;
	}

	if (IS_SET(item->GetAntiFlag(), ITEM_ANTIFLAG_SELL))
		return;

	DWORD dwPrice;

	if (bCount == 0 || bCount > item->GetCount())
		bCount = item->GetCount();

	dwPrice = SellPrice(ch,item,bCount);
	
	//세금 계산
	int iVal = 3; // SellPrice already applies tax and the character's Yang blessing.

	if (test_server)
		sys_log(0, "Sell Item price id %d %s itemid %d", ch->GetPlayerID(), ch->GetName(), item->GetID());

	const int64_t nTotalMoney = static_cast<int64_t>(ch->GetGold()) + static_cast<int64_t>(dwPrice);

	if (GOLD_MAX <= nTotalMoney)
	{
		sys_err("[OVERFLOW_GOLD] id %u name %s gold %u", ch->GetPlayerID(), ch->GetName(), ch->GetGold());
		ch->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("20억냥이 초과하여 물품을 팔수 없습니다."));
		return;
	}

	// 20050802.myevan.상점 판매 로그에 아이템 ID 추가
	sys_log(0, "SHOP: SELL: %s item name: %s(x%d):%u price: %u", ch->GetName(), item->GetName(), bCount, item->GetID(), dwPrice);

	if (iVal > 0)
		ch->ChatPacket(CHAT_TYPE_INFO, LC_TEXT("판매금액의 %d %% 가 세금으로 나가게됩니다"), iVal);

	DBManager::instance().SendMoneyLog(MONEY_LOG_SHOP, item->GetVnum(), dwPrice);

	if (bCount == item->GetCount())
	{
		// 한국에는 아이템을 버리고 복구해달라는 진상유저들이 많아서
		// 상점 판매시 속성로그를 남긴다.
		if (LC_IsYMIR())
			item->AttrLog();

		ITEM_MANAGER::instance().RemoveItem(item, "SELL");
	}
	else
		item->SetCount(item->GetCount() - bCount);

	ch->PointChange(POINT_GOLD, dwPrice, false);
}

bool CompareShopItemName(const SShopItemTable& lhs, const SShopItemTable& rhs)
{
	TItemTable* lItem = ITEM_MANAGER::instance().GetTable(lhs.vnum);
	TItemTable* rItem = ITEM_MANAGER::instance().GetTable(rhs.vnum);
	if (lItem && rItem)
		return strcmp(lItem->szLocaleName, rItem->szLocaleName) < 0;
	else
		return true;
}

bool ConvertToShopItemTable(IN CGroupNode* pNode, OUT TShopTableEx& shopTable)
{
	if (!pNode->GetValue("vnum", 0, shopTable.dwVnum))
	{
		sys_err("Group %s does not have vnum.", pNode->GetNodeName().c_str());
		return false;
	}

	if (!pNode->GetValue("name", 0, shopTable.name))
	{
		sys_err("Group %s does not have name.", pNode->GetNodeName().c_str());
		return false;
	}
	
	if (shopTable.name.length() >= SHOP_TAB_NAME_MAX)
	{
		sys_err("Shop name length must be less than %d. Error in Group %s, name %s", SHOP_TAB_NAME_MAX, pNode->GetNodeName().c_str(), shopTable.name.c_str());
		return false;
	}

	std::string stCoinType;
	if (!pNode->GetValue("cointype", 0, stCoinType))
	{
		stCoinType = "Gold";
	}
	
	if (utils::iequals(stCoinType, "Gold"))
	{
		shopTable.coinType = SHOP_COIN_TYPE_GOLD;
	}
	else if (utils::iequals(stCoinType, "SecondaryCoin"))
	{
		shopTable.coinType = SHOP_COIN_TYPE_SECONDARY_COIN;
	}
	else
	{
		sys_err("Group %s has undefine cointype(%s).", pNode->GetNodeName().c_str(), stCoinType.c_str());
		return false;
	}

	CGroupNode* pItemGroup = pNode->GetChildNode("items");
	if (!pItemGroup)
	{
		sys_err("Group %s does not have 'group items'.", pNode->GetNodeName().c_str());
		return false;
	}

	int itemGroupSize = pItemGroup->GetRowCount();
	std::vector <TShopItemTable> shopItems(itemGroupSize);
	if (itemGroupSize >= SHOP_HOST_ITEM_MAX_NUM)
	{
		sys_err("count(%d) of rows of group items of group %s must be smaller than %d", itemGroupSize, pNode->GetNodeName().c_str(), SHOP_HOST_ITEM_MAX_NUM);
		return false;
	}

	for (int i = 0; i < itemGroupSize; i++)
	{
		if (!pItemGroup->GetValue(i, "vnum", shopItems[i].vnum))
		{
			sys_err("row(%d) of group items of group %s does not have vnum column", i, pNode->GetNodeName().c_str());
			return false;
		}
		
		if (!pItemGroup->GetValue(i, "count", shopItems[i].count))
		{
			sys_err("row(%d) of group items of group %s does not have count column", i, pNode->GetNodeName().c_str());
			return false;
		}
		if (!pItemGroup->GetValue(i, "price", shopItems[i].price))
		{
			sys_err("row(%d) of group items of group %s does not have price column", i, pNode->GetNodeName().c_str());
			return false;
		}
	}
	std::string stSort;
	if (!pNode->GetValue("sort", 0, stSort))
	{
		stSort = "None";
	}

	if (utils::iequals(stSort, "Asc"))
	{
		std::sort(shopItems.begin(), shopItems.end(), CompareShopItemName);
	}
	else if(utils::iequals(stSort, "Desc"))
	{
		std::sort(shopItems.rbegin(), shopItems.rend(), CompareShopItemName);
	}

	CGrid grid = CGrid(5, 9);
	int iPos;

	memset(&shopTable.items[0], 0, sizeof(shopTable.items));

	for (int i = 0; i < shopItems.size(); i++)
	{
		TItemTable * item_table = ITEM_MANAGER::instance().GetTable(shopItems[i].vnum);
		if (!item_table)
		{
			sys_err("vnum(%d) of group items of group %s does not exist", shopItems[i].vnum, pNode->GetNodeName().c_str());
			return false;
		}

		iPos = grid.FindBlank(1, item_table->bSize);

		grid.Put(iPos, 1, item_table->bSize);
		shopTable.items[iPos] = shopItems[i];
	}

	shopTable.byItemCount = shopItems.size();
	return true;
}

bool CShopManager::ReadShopTableEx(const char* stFileName)
{
	// file 유무 체크.
	// 없는 경우는 에러로 처리하지 않는다.
	FILE* fp = fopen(stFileName, "rb");
	if (NULL == fp)
		return true;
	fclose(fp);

	CGroupTextParseTreeLoader loader;
	if (!loader.Load(stFileName))
	{
		sys_err("%s Load fail.", stFileName);
		return false;
	}

	CGroupNode* pShopNPCGroup = loader.GetGroup("shopnpc");
	if (NULL == pShopNPCGroup)
	{
		sys_err("Group ShopNPC is not exist.");
		return false;
	}

	typedef std::multimap <DWORD, TShopTableEx> TMapNPCshop;
	TMapNPCshop map_npcShop;
	for (int i = 0; i < pShopNPCGroup->GetRowCount(); i++)
	{
		DWORD npcVnum;
		std::string shopName;
		if (!pShopNPCGroup->GetValue(i, "npc", npcVnum) || !pShopNPCGroup->GetValue(i, "group", shopName))
		{
			sys_err("Invalid row(%d). Group ShopNPC rows must have 'npc', 'group' columns", i);
			return false;
		}
		std::transform(shopName.begin(), shopName.end(), shopName.begin(), (int(*)(int))std::tolower);
		CGroupNode* pShopGroup = loader.GetGroup(shopName.c_str());
		if (!pShopGroup)
		{
			sys_err("Group %s is not exist.", shopName.c_str());
			return false;
		}
		TShopTableEx table;
		if (!ConvertToShopItemTable(pShopGroup, table))
		{
			sys_err("Cannot read Group %s.", shopName.c_str());
			return false;
		}
		if (m_map_pkShopByNPCVnum.find(npcVnum) != m_map_pkShopByNPCVnum.end())
		{
			sys_err("%d cannot have both original shop and extended shop", npcVnum);
			return false;
		}
		
		map_npcShop.insert(TMapNPCshop::value_type(npcVnum, table));	
	}

	for (TMapNPCshop::iterator it = map_npcShop.begin(); it != map_npcShop.end(); ++it)
	{
		DWORD npcVnum = it->first;
		TShopTableEx& table = it->second;
		if (m_map_pkShop.find(table.dwVnum) != m_map_pkShop.end())
		{
			sys_err("Shop vnum(%d) already exists", table.dwVnum);
			return false;
		}
		TShopMap::iterator shop_it = m_map_pkShopByNPCVnum.find(npcVnum);
		
		LPSHOPEX pkShopEx = NULL;
		if (m_map_pkShopByNPCVnum.end() == shop_it)
		{
			pkShopEx = M2_NEW CShopEx;
			pkShopEx->Create(0, npcVnum);
			m_map_pkShopByNPCVnum.insert(TShopMap::value_type(npcVnum, pkShopEx));
		}
		else
		{
			pkShopEx = dynamic_cast <CShopEx*> (shop_it->second);
			if (NULL == pkShopEx)
			{
				sys_err("WTF!!! It can't be happend. NPC(%d) Shop is not extended version.", shop_it->first);
				return false;
			}
		}

		if (pkShopEx->GetTabCount() >= SHOP_TAB_COUNT_MAX)
		{
			sys_err("ShopEx cannot have tab more than %d", SHOP_TAB_COUNT_MAX);
			return false;
		}

		if (pkShopEx->GetVnum() != 0 && m_map_pkShop.find(pkShopEx->GetVnum()) != m_map_pkShop.end())
		{
			sys_err("Shop vnum(%d) already exist.", pkShopEx->GetVnum());
			return false;
		}
		m_map_pkShop.insert(TShopMap::value_type (pkShopEx->GetVnum(), pkShopEx));
		pkShopEx->AddShopTable(table);
	}

	return true;
}
