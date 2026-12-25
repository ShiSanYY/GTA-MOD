-- GTA VI 1.0.2.1. Only actions can be issued. Extra IDs identify furniture,
-- e.g. a bench that also has a marker for a diner. Never play an unknown ID.
local byMarker={}
local function family(label, actions, extra, wide)
    assert(#actions>0,"empty family")
    local group={label=label,actions=actions,wide=wide}
    local function index(id)
        assert(not byMarker[id], "ambiguous marker")
        byMarker[id]=group
    end
    for _,row in actions do index(row[2]) end
    for _,id in extra or {} do index(id) end
end

family("长椅",{{"坐下",0x17B79495},{"翘腿",0x051AB0CF},{"看地图",0x6E0D3E3D},{"放松",0xF8E3AE4C},{"向左看",0x328D429D},{"向右看",0x2149B141}},{0xEF21B7ED,0xB8C21A33,0xD764A948,0x4867E9C3,0xF78A278D,0x866C9F36,0x566C7BF6,0x9C97D974,0x974D2A56,0xA57A1677,0x77B8BC60})
family("无靠背长椅",{{"坐下",0xC5704764},{"读书",0x0A143E92}},{0xFA6446E1,0x1A1B46E1,0x7CFBB958,0xBE8F8536,0xB49A8780,0xEC2D319A})
family("桌边长椅",{{"坐下",0x729E8342}},{0xA9947E59,0x695765E2,0xA6268CB2})
family("椅子",{{"坐下",0xC14878ED},{"读书",0x0F8B1DBB},{"看杂志",0xF235D2D9},{"放松",0x037D369F},{"打盹",0x6826476F}},{0x4B54EE60,0xE85BCC38,0x3168E410,0xCE2530B4,0x96AD9101,0x53646925,0x6808DD13,0x3780F770,0xBC8ECB21,0x7DBC70E5,
   0xD2CB9D8A,0xAE3E9BAF,0x39BD2F54,0x0F1D26A4,0x74D507F6,0x48C37295,0xAB48B0A6,0x089A2D90,
   0xCA2CBE6E,0x3CA30931,0x42621340,0x5CA8AF8C,0x7EE32C55,0xAA9A1B77,0xD7D3912D,0xBA722BE2,
   0x66C55B51,0x293DB535,0xFB2EBD32,0x91322A9F,0xAF47382D})
family("桌边椅",{{"坐下",0xD2D9032D},{"读书",0xC4FC24F9},{"看地图",0xB9E863BA},{"等待",0xA8D07DD7},{"填字游戏",0xCBA221F0},{"看菜单",0xD86B0139}},{0xCA681FE7,0x15EA3162,0x8E11908E,0x3E5C6B0D,0x0B55B37F,0x168CA99E,0xCECC546E,0x1D47D2B5,0xBC102F77,
   0x90012D10,0x1FE6514D,0xE7B42FE6,0x8EBFF16B,0x136EB74D,0x81495A48,0xAEAA827B,0x7ABC10C3,
   0x60CA0367,0x81769ACA,0xCAB26CE5,0xEF965A76,0x18E41A64,0x277906BC})
family("扶手椅",{{"坐下",0xBB88C18B},{"放松",0x1E0970E9}},{0xF7E1DF3B,0x1EDC8D07,0x00F53088})
family("塑料椅",{{"坐下",0x84BD61F5}})
family("矮凳",{{"坐下",0x27CE4DE8}})
family("办公椅",{{"坐下",0xBC6C3E39}})
family("办公桌",{{"坐下",0xCEDDB381}})
family("沙发左侧",{{"坐下",0xADAF4F1A},{"放松",0x29CA37CC}},{0x7F189239,0x6E4D81EE})
family("沙发中间",{{"坐下",0x2D54E64B},{"放松",0x966C6544},{"看电视",0xA16BAC02}},{0xBB15628B,0xDCB81ADD})
family("沙发右侧",{{"坐下",0x0735256D},{"放松",0x3934354A},{"看电视",0x2ED39A75}},{0x8A3FD5BC,0xE401DEB2})
family("台阶",{{"坐下",0xC0364B35},{"阅读",0xDEFE3FE2}},{0xAB1DF317,0x878CF877})
family("路沿",{{"坐下",0x780C425A}},{0xD7D5DC84,0xA2141127})
family("矮墙",{{"坐下",0x8236B885},{"抬腿",0xA581424F}},{0x35CACE9E,0xB3E7E372})
family("看台",{{"坐下",0x59BAD196}})
family("野餐桌",{{"坐下",0xE6D08502}})
family("高脚凳",{{"坐下",0x6AA8ED08}},{0xA1E6D488,0xCAC616B9,0x1A751DE6,0xBEA3A7FB})
family("吧台高脚凳",{{"坐下",0xE82C6C29},{"向左看",0x4A729802},{"向右看",0x7140C83A}},{0x57C84545,0x900DBE8E,0x016476CC,0x92D987A4,0xE2E43BC4,0xAE384ECD,0x65287E0A})
family("吧台靠背凳",{{"坐下",0xEB212A8A},{"向左看",0xC66DB5BB},{"向右看",0x3A9258BF}},{0x89271C8D,0x1CDC344C,0x757E6B1D,0xA145FEF1,0x1BEEFE3C,0x70BFC1BB,0x924E8263,0x81D23972})
family("沙滩椅",{{"坐下",0x3A7AD3F6},{"晒太阳",0x18171368},{"阅读",0x162319AD}},{0xDE4B0E24})
family("地面",{{"坐下",0xA1D77BBF},{"读书",0x407C522C},{"放松",0x1C9DE9F9}},{0x6DD7B1BD,0x14B8208E,0x74A70E3A,0x5ECF315D,0x0567F8BF,0xCC094284})
family("墙边地面",{{"靠墙坐下",0x928D0B65}},{0xB5C3659E,0x302E67D2,0xFF57ED99,0x76E04655})

-- A lying marker may be centred along the full bench. Keep it away from
-- individual sitting slots and never assume an ordinary bench fits a sleeper.
family("长椅卧位",{{"躺下休息",0x382DEFF5}},nil,true)
family("平躺椅",{{"仰卧晒太阳",0xAED6A34C},{"俯卧晒太阳",0x256E182A}})
family("地面俯卧",{{"休息",0xCCB80502},{"读书",0x34F47057},{"晒太阳",0xE2BCA31D}},{0x79245B1C,0x6F76B60F})
family("地面仰卧",{{"躺下",0xC244946D},{"阅读",0x35BCF519},{"晒太阳",0xB8843E57}},{0x9074D356})
family("地面左侧卧",{{"侧卧",0x6F797360},{"阅读",0x7D0FFA51}},{0x2693B4B1})
family("地面右侧卧",{{"侧卧",0x26BCB2F2},{"阅读",0xFF0745A0}},{0xC246109D})
family("遮阳床左侧",{{"左侧卧",0x02798CD9},{"右侧卧",0x0EC4A567},{"阅读",0xCDB3E362}},{0xA8FEBF47})
family("遮阳床右侧",{{"左侧卧",0x77B22742},{"右侧卧",0xF2B9D1CF},{"阅读",0xFEBC1160}},{0x46A5C780})

-- Direction is part of the anchor. Never turn a side lean into a back lean.
family("墙面",{{"靠墙",0xC5B2C76A},{"环顾",0xBCCE7A16}},{0x4226A092,0x289A69E5,0xB0941CD8,0xCEFCE586,0x21E44859,0xCA48D531,0xE1D399AD,0xF0BC5E67})
family("墙面左侧",{{"侧靠",0x8B90CC21}},{0xE7ECB39A,0x7187F3F7,0xEDFDA589})
family("墙面右侧",{{"侧靠",0xCFCF7AA5}},{0xC5B83646,0x48E3E85C,0x45E20082})
family("栏杆",{{"扶栏",0xE947F606},{"拍照",0x7CCD8C4E}},{0x2DBAD9FC,0xF3343A59,0x6BBA8379,0x17674F9D,0x68438411})
family("栏杆背面",{{"背靠栏杆",0x0C7F9D6F}},{0x215F6001,0xDA9A5D5D})
family("栏杆左侧",{{"侧靠",0x9543A08E}},{0x8AA25F61,0x84C72295,0xAA84BF09})
family("栏杆右侧",{{"侧靠",0xA45F2C99}},{0x205E9E41,0x5E34CE62,0xAAB38CF3})
family("吧台",{{"倚靠",0xEDB262C5}},{0x22244739})
family("吧台背面",{{"背靠",0xCC6AFF08}})
family("柜台",{{"倚靠",0xA36A0FA0},{"发短信",0xBCD362C5}},{0xE713B2CA})
family("柜台背面",{{"背靠",0x3039478F}},{0xD123DC52})
family("锻炼",{{"仰卧起坐",0x30CF8238}})
family("瑜伽",{{"练瑜伽",0xEF7C9ECA}})
family("栏杆拉伸",{{"拉伸",0xB16F0A09}})
family("检查",{{"查看",0xA1784D18}})
family("记录",{{"填写记录",0xA5644C72}})
family("清洁",{{"擦吧台",0xBAE80858}})
family("围网",{{"扶围网",0xED4A0E06}})
family("街边",{{"拍照",0xF7356024},{"举高拍照",0x8DCC66AD},{"自拍",0x966B6182}},{0x53C5566F,0x924F0761,0x8EC5546E,0xA98783F1})
return byMarker
