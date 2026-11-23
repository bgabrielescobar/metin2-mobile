    bool inventoryComparing=false;

    unsigned ComparableWearMask()const{
        const auto* selected=SelectedInventoryItem();
        if(!selected||inventorySelected>=270)return 0;
        const auto label=itemLabels.find(selected->vnum);
        return label!=itemLabels.end()&&!label->second.use?label->second.wear:0;
    }
    const m2::net::InventoryItem* EquippedForComparison(unsigned mask)const{
        const auto& items=game.Inventory();
        for(unsigned bit=0;bit<EquipmentSlots.size();++bit){
            if(!(mask&(1u<<bit)))continue;
            if(const auto* item=m2::net::FindInventoryItem(items,{1,std::uint16_t(270+EquipmentSlots[bit])}))return item;
            if(bit==7)if(const auto* item=m2::net::FindInventoryItem(items,{1,278}))return item;
        }
        return nullptr;
    }
    Rect ComparisonButtonRect()const{
        const auto r=InventoryInfoRect();
        return {r.x+r.w-146,r.y+(r.h-44)/2,132,44};
    }
    Rect ComparisonCloseRect()const{return {424,604,176,42};}
    static std::string AttributeName(unsigned type){
        constexpr std::array<const char*,17> first{{
            "", "Vida máxima", "Maná máximo", "Vitalidad", "Inteligencia", "Fuerza", "Destreza",
            "Vel. de ataque", "Vel. de movimiento", "Vel. de hechizo", "Regeneración de vida",
            "Regeneración de maná", "Prob. de veneno", "Prob. de aturdir", "Prob. de ralentizar",
            "Prob. de crítico", "Prob. de penetración"
        }};
        if(type>0&&type<first.size())return first[type];
        switch(type){
        case 17:return "Fuerza contra humanos";
        case 18:return "Fuerza contra animales";
        case 27:return "Bloqueo";
        case 28:return "Evasión";
        case 29:return "Resistencia a espada";
        case 37:return "Resistencia mágica";
        case 53:return "Valor de ataque";
        case 54:return "Valor de defensa";
        case 63:return "Fuerza contra monstruos";
        case 69:return "Vida máxima (%)";
        case 70:return "Maná máximo (%)";
        case 71:return "Daño de habilidad";
        case 72:return "Daño medio";
        default:return "Bono "+std::to_string(type);
        }
    }
    void DrawInventoryComparison(d3dlite::Device& dev)const{
        const auto* selected=SelectedInventoryItem();
        const auto mask=ComparableWearMask();
        if(!selected||!mask)return;
        const auto* equipped=EquippedForComparison(mask);
        const Rect panel{188,100,648,570};
        const std::array<float,2> columns{{484,702}};
        Board(dev,panel);
        Text(dev,"Comparar equipo",512,139,.91f);
        Text(dev,"Mochila",columns[0],174,.68f,0xffffd087);
        Text(dev,"Equipado",columns[1],174,.68f,0xffffd087);
        const std::array<const m2::net::InventoryItem*,2> entries{{selected,equipped}};
        std::map<unsigned,std::array<int,2>> bonuses;
        for(unsigned side=0;side<entries.size();++side){
            const auto* item=entries[side];
            const auto title=item?ItemName(item->vnum):"Sin pieza equipada";
            const float size=std::min(.69f,200.f/std::max(1.f,TextWidth(title)));
            Text(dev,title,columns[side],202,size);
            if(!item)continue;
            const auto label=itemLabels.find(item->vnum);
            if(label!=itemLabels.end()&&label->second.level)
                Text(dev,"Nivel mínimo "+std::to_string(label->second.level),columns[side],226,.56f);
            for(const auto& bonus:item->attributes)if(bonus.type&&bonus.value)bonuses[bonus.type][side]+=bonus.value;
        }
        Text(dev,"Bonos añadidos",302,260,.69f);
        if(bonuses.empty())Text(dev,"Sin bonos añadidos",512,308,.64f,0xffc6bba6);
        float y=287;
        for(const auto& [type,values]:bonuses){
            const auto label=AttributeName(type);
            const float size=std::min(.6f,214.f/std::max(1.f,TextWidth(label)));
            Text(dev,label,210+TextWidth(label,size)/2,y,size);
            for(unsigned side=0;side<values.size();++side){
                const auto value=values[side];
                const auto text=value>0?"+"+std::to_string(value):value<0?std::to_string(value):"-";
                Text(dev,text,columns[side],y,.62f);
            }
            y+=22;
        }
        NpcButton(dev,ComparisonCloseRect(),"Volver al inventario",inventoryPressed==7);
    }
