// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <span>

// Identifiers in engine registration order, not INI entry keys. See MIGRATION.md.
// tools/campaign_refs.py reads these same arrays for offline map conversion.
namespace CampaignRefs::Stock {
using IDs = std::span<const char* const>;
struct Registry {
    IDs countries, animations, weapons, voxelAnims, superWeapons;
    IDs buildings, units, infantry, aircraft;
};

// stock RA2 ini 4a17a475 3b6533be
inline constexpr const char* RA2Countries[] = {
    "Americans", "Alliance", "French", "Germans", "British", "Africans", "Arabs", "Confederation",
    "Russians", "GDI", "Nod", "Neutral", "Special",
};
inline constexpr const char* RA2Animations[] = {
    "TWLT100", "ELECTRO", "H2O_EXP1", "H2O_EXP2", "H2O_EXP3", "PARACH", "PARABOMB", "RING",
    "BAZAPPA", "PIFF", "PIFFPIFF", "GUNFIRE", "MONEY", "MLTIMISL", "HEALONE", "HEALALL",
    "ARMOR", "CHEMISLE", "CLOAK", "FIREPOWR", "MGUN-N", "MGUN-NE", "MGUN-E", "MGUN-SE",
    "MGUN-S", "MGUN-SW", "MGUN-W", "MGUN-NW", "VETERAN", "REVEAL", "SHROUDX", "GAPOWR_A",
    "GAPOWR_AD", "NARADR_A", "NARADR_AD", "GAWEAP_1", "GAWEAP_2", "GAWEAP_A", "GAWEAP_B", "GAWEAP_C",
    "GAWEAP_D", "GAPILE_A", "GAPILE_B", "NAPULS_A", "GACTWR_A", "GACTWR_B", "GACTWR_C", "GACTWR_D",
    "GAPILE_C", "GAWEAP_BD", "NASTLH_A", "NASTLH_AD", "GACNSTMK", "GACNST_A", "GACNST_AD", "GACNST_B",
    "GACNST_C", "GACNST_CD", "GACNST_D", "NAHAND_A", "NAHAND_B", "NAHAND_BD", "GAPILE_CD", "NATMPL_A",
    "NATMPLMK", "NAREFN_A", "NAREFN_B", "NAREFN_C", "GAHPAD_A", "GAHPAD_AD", "GAPOWR_B", "GADEPT_A",
    "GADEPT_AD", "GADEPT_B", "GATECH_A", "GATECH_AD", "NATECH_A", "NAWAST_A", "NAWAST_AD", "NAWAST_B",
    "NAWAST_BD", "NAOBEL_A", "NAMISL_A", "NAMISL_AD", "NAMISL_B", "NAMISL_BD", "GAFIRE_A", "GAFIRE_B",
    "GAFIRE_C", "NAREFN_AR", "NAPOST_A", "NAPOST_AD", "NAPOST_B", "WA01X", "WA02X", "WA03X",
    "WA04X", "WB01X", "WB02X", "WB03X", "WB04X", "WC01X", "WC02X", "WC03X",
    "WC04X", "WD01X", "WD02X", "WD03X", "WD04X", "NAOBEL_B", "GADEPT_D", "GADEPT_DD",
    "GASILO_A", "GASILO_AD", "GASILO_B", "GASILO_BD", "NAPOWR_A", "NAPOWR_AD", "CAHOSP_A", "NAAPWR_A",
    "NAAPWR_AD", "GASPOT_A", "GASPOT_AD", "CTDAM_A", "CTDAM_AD", "TUNTOP01", "TUNTOP02", "TUNTOP03",
    "TUNTOP04", "NTPYRA_A", "NTPYRA_AD", "GADPSAMK", "PULSBALL", "GAFSDF_A", "CAARMR_A", "GADPSA_A",
    "GATICK_A", "GATICKMK", "CAARAY_A", "CAARAY_B", "CAARAY_C", "CAARAY_CD", "CAARAY_D", "CAARAY_DD",
    "GAICBM_A", "GAICBMMK", "NAHPAD_A", "NAHPAD_AD", "CARYLAND", "DROPLAND", "TWLT026", "TWLT036",
    "TWLT050", "TWLT070", "TWLT070T", "TWLT100I", "S_BANG16", "S_BANG24", "S_BANG34", "S_BANG48",
    "S_BRNL20", "S_BRNL30", "S_BRNL40", "S_BRNL58", "S_CLSN16", "S_CLSN22", "S_CLSN30", "S_CLSN42",
    "S_CLSN58", "S_TUMU22", "S_TUMU30", "S_TUMU42", "S_TUMU60", "RING1", "IONBEAM", "SQDG_N",
    "SQDG_NE", "SQDG_E", "SQDG_SE", "SQDG_S", "SQDG_SW", "SQDG_W", "SQDG_NW", "SQDG",
    "FIRE01", "FIRE02", "FIRE03", "GARADR_A", "GARADR_AD", "NASAM_A", "EMP_FX01", "SMKPUFF",
    "V3TRAIL", "V3TAKOFF", "NUKEANIM", "NUKEBALL", "HTRKPUFF", "IRONFX", "IRONBLST", "WARPIN",
    "WARPOUT", "WARPAWAY", "GAREFNBB", "GAREFNL1", "GAREFNL2", "GAREFNL3", "GAREFNOR", "CAGRD1_A",
    "GAREFNL4", "INFDIE", "DBRIS1LG", "DBRIS1SM", "DBRIS2LG", "DBRIS2SM", "DBRIS3LG", "DBRIS3SM",
    "DBRIS4LG", "DBRIS4SM", "DBRIS5LG", "DBRIS5SM", "DBRIS6LG", "DBRIS6SM", "DBRIS7LG", "DBRIS7SM",
    "DBRIS8LG", "DBRIS8SM", "DBRIS9LG", "DBRIS9SM", "DBRS10LG", "DBRS10SM", "DEATH_A", "DEATH_B",
    "DEATH_C", "DEATH_D", "DEATH_E", "DEATH_F", "DROPPOD", "DROPPOD2", "FLAMEGUY", "YURIDIE",
    "NUKEDIE", "EXPLOSML", "EXPLOMED", "EXPLOLRG", "XGRYMED1", "XGRYMED2", "XGRYSML1", "XGRYSML2",
    "PULSE", "WAKE1", "WAKE2", "BEACON", "CHRONOFD", "CHRONOTG", "NUKETO", "NUKEPUFF",
    "CRYSTAL1", "CRYSTAL2", "CRYSTAL3", "CRYSTAL4", "BIGBLUE", "SGRYSMK1", "INVISO", "NAPSIS_A",
    "NAPSIS_AD", "PSIWARN", "GACNST_BD", "GAYARD_A", "GAYARD_B", "NAFLAKMK", "UCFLASH", "UCELEC",
    "UCBLOOD", "CAAIRPMK", "GAWEAP_3", "GAWEAP_4", "NAWEAP_3", "NAWEAP_4", "GAAIRCMK", "CAOILD_A",
    "NAREFNL1", "NAREFNL2", "NAREFNL3", "NAREFNL4", "NACNST_A", "NACNST_B", "NACNST_C", "NAREFNOR",
    "NACLON_A", "NANRCT_A", "NATSLA_A", "CHRONOBM", "CHRONOAR", "GACSPH_A", "GACSPH_E", "GACSPH_F",
    "GACSPH_FD", "GACSPH_G", "GACSPH_H", "GACSPH_HD", "CAWSH12A", "CAWSH12D", "NACNSTD", "DBRI-WM1",
    "DBRI-WM2", "DBRI-WM3", "NAMISL_E", "NAMISL_F", "NAMISL_G", "NAMISL_H", "CAAIRP_A", "WCCLOUD1",
    "WCCLOUD2", "WCCLOUD3", "WCLBOLT1", "WCLBOLT3", "WCLBOLT4", "EXPLOLB", "CAUSFGL_A", "DBRI-WM4",
    "DBRI-WM5", "DBRI-WM6", "GAWETH_E", "GAWETH_F", "GAWETH_FD", "GAWETH_G", "GAWETH_H", "GAWETH_HD",
    "NAIRON_A", "TWNK1", "NAYARD_A", "NAYARD_B", "NAYARD_C", "NAYARD_D", "CAWS01DM", "NATSLA_B",
    "NATSLA_BD", "GAPRIS_A", "GAPRIS_AD", "CHRONOSK", "CAWA14DM", "GAPRISDM", "NACNST_BD", "GAWEAP_AD",
    "GAWEAP_1D", "GAWEAP_2D", "GAWEAP_3D", "GAWEAP_4D", "GACSPH_GD", "GAAIRC_A", "GAAIRC_AD", "GAAIRC_B",
    "GAAIRC_BD", "GAAIRC_C", "GAAIRC_CD", "NAYARD_AD", "NAYARD_BD", "NAYARD_CD", "NAYARD_DD", "NATSLA_AD",
    "CARUS01D", "GACSPH_ED", "NAREFNL1D", "NAREFNL2D", "NAREFNL3D", "NAREFNL4D", "NAWEAP_1", "NAWEAP_2",
    "NAWEAP_1D", "NAWEAP_2D", "NAWEAP_3D", "NAWEAP_4D", "NAWEAP_A", "NAWEAP_AD", "GAOREP_A", "GAOREP_AD",
    "CAPARS12D", "CACHIG04D", "CACHIG05D", "NANRCT_AD", "GASPST_A", "GASPST_AD", "NACLON_AD", "CAWSH18A",
    "NAIRON_AD", "GAPILE_AD", "GAYARD_C", "GAYARD_CD", "GAYARD_D", "GAYARD_DD", "GAYARD_AD", "NAPSYA_A",
    "NAPSYA_AD", "NAPSYB_A", "NAPSYB_AD", "GADEPT_BD", "GADEPT_C", "GADEPT_CD", "CAOUTP_A", "CAOUTP_AD",
    "CAOUTP_B", "CAOUTP_BD", "CAOUTP_C", "CAOUTP_CD", "CAOUTP_D", "CAOUTP_DD", "NADEPT_B", "NADEPT_BD",
    "NADEPT_C1", "NADEPTBB", "NADEPT_C2", "NADEPT_C3", "NADEPT_C4", "NADEPT_C5", "NADEPT_C6", "CAMSC06A",
    "CARUFGL_A", "CAFRFGL_A", "CAIRFGL_A", "CACUFGL_A", "CASKFGL_A", "CALBFGL_A", "CAWA19_A", "CAWA19_AD",
    "CASTL04DM", "CAHOSP_AD", "NACNST_CD", "GAPRIS_B", "GAPRIS_BD", "GAGAP_A", "GAGAP_AD", "GAGAPMK",
    "BEHIND", "NACNST_AD", "CAGEFGL_A", "CAUKFGL_A", "CAPOFGL_A", "NAIRON_F", "NAIRON_FD", "NAIRON_H",
    "NAIRON_HD", "NAIRON_G", "NAIRON_GD", "NAIRON_E", "NAIRON_ED", "CANY04DM", "KTSTLEXP", "DEMTEXP",
    "GCMUZZLE", "VTEXPLOD", "VTMUZZLE", "CRIVEXP", "CRIVEXP2", "TSTIMPCT", "BRRLEXP1", "BRRLEXP2",
    "GAYARD_S1", "GAYARD_S2", "GAYARD_S3", "MININUKE", "CAPR01DM", "NAYARD_S1", "NAYARD_S2", "NAYARD_S3",
    "NAMISL_ED", "NAMISL_FD", "NAMISL_GD", "NAMISL_HD", "GAAIRCBB", "CAWA19_AG", "CAPR11DM", "ARRWDEST",
    "ARRWN", "ARRWS", "ARRWE", "ARRWW", "ARRWNW", "ARRWNE", "ARRWSW", "ARRWSE",
    "CAMOV01_A", "CAMOV01_AD", "CAMOV02_A", "CAMOV02_AD", "CAOILD_F", "CAOILD_AD", "CAOUTP_F", "CAHOSP_F",
    "CAAIRP_F", "SPEED", "NAYARD_S1D", "NAYARD_S2D", "NAYARD_S3D", "GAYARD_S1D", "GAYARD_S2D", "GAYARD_S3D",
    "SMOKEY2", "TWLT024", "gtpowexp", "tstlexp", "DBRIS8LGDBRS10LG", "CAWA15DM", "CACH06DM", "APMUZZLE",
    "YURICNTL", "BBBLELRG", "MININUKE - added 11/30", "APOCEXP", "VEINATAC", "xxxx",
};
inline constexpr const char* RA2Weapons[] = {
    "Vulcan2", "NukeCarrier", "AlliedOccupyW", "SovietOccupyW", "Vulcan", "RedEye2", "CoilBolt", "OPCoilBolt",
    "PrismShot", "PrismSupport", "BarrelExplosion", "GrandCannonWeapon", "NukePayload", "FlakWeapon", "HoverMissile", "OilExplosion",
    "EiffelBolt", "MayanPrism", "Maverick", "MaverickE", "HornetBomb", "HornetCollision", "HornetBombE", "ASWBomb",
    "ASWCollision", "ParaDropWeapon", "Maverick2", "Maverick2E", "20mmRapid", "20mmRapidE", "120mmx", "MammothTusk",
    "120mmxE", "120mm", "120mmE", "105mm", "105mmE", "HornetLauncher", "V3Launcher", "BlimpBomb",
    "BlimpBombE", "DroneJump", "VirtualScanner", "FlakTrackGun", "FlakTrackAAGun", "FlakTrackGunE", "FlakTrackAAGunE", "155mm",
    "ASWLauncher", "155mmE", "SubTorpedo", "SubTorpedoE", "Medusa", "MedusaE", "DredLauncher", "BlackHawkCannon",
    "BlackHawkCannonE", "SquidGrab", "SquidPunch", "SquidGrabE", "SquidPunchE", "SonicZap", "SonicZapE", "SABOT",
    "SABOTE", "HowitzerGun", "TankBolt", "TankBoltE", "90mm", "Comet", "SuperComet", "CometFragment",
    "TeslaFragment", "SuperCometFragment", "FlakWeaponE", "MirageGun", "MirageGunE", "CRNuke", "HoverMissileE", "RepairBullet",
    "CRM60", "CRFlakGuyGun", "CRMP5", "AWPE", "CRElectricBolt", "CRMindControl", "CRRadBeamWeapon", "CRNeutronRifle",
    "CRTerrorBomb", "CowShot", "DefaultDeathWeapon", "Demobomb", "M60", "Para", "M60E", "ParaE",
    "M1Carbine", "M1CarbineE", "ElectricBolt", "AssaultBolt", "ElectricBoltE", "DefuseKit", "20mm", "20mmE",
    "MP5", "Sapper", "MP5E", "MindControl", "PsiWave", "IvanBomber", "IvanBomberE", "RadBeamWeapon",
    "RadEruptionWeapon", "RadBeamWeaponE", "BadTeeth", "Pistola", "V3Cluster", "NeutronRifle", "NeutronRifleE", "MakeupKit",
    "ChronoMP5", "FakeC4", "ChronoMP5E", "MindControlE", "SuperMindControl", "AWP", "AlligatorBite", "DoublePistols",
    "DoublePistolsE", "FlakGuyGun", "FlakGuyAAGun", "FlakGuyGunE", "FlakGuyAAGunE", "TerrorBomb", "GoodTeeth", "BearBite",
    "ChimpBite",
};
inline constexpr const char* RA2VoxelAnims[] = {
    "PIECE", "TIRE", "GASTANK", "SONICTURRET", "4TNKTURRET", "CRYSTAL01", "CRYSTAL02", "METEOR01",
    "METEOR02", "PEBBLE",
};
inline constexpr const char* RA2SuperWeapons[] = {
    "MultiSpecial", "IronCurtainSpecial", "LightningStormSpecial", "ChronoSphereSpecial", "ChronoWarpSpecial", "ParaDropSpecial", "AmericanParaDropSpecial",
};
inline constexpr const char* RA2Buildings[] = {
    "GAPOWR", "GAREFN", "GACNST", "GAPILE", "GASAND", "GADEPT", "GATECH", "GAWEAP",
    "CALAB", "NAPOWR", "NATECH", "NAHAND", "GAWALL", "NARADR", "NAWEAP", "NAREFN",
    "NAWALL", "CAHSE07", "NAPSIS", "NAWAST", "NALASR", "NASAM", "GARADR", "GAYARD",
    "NAIRON", "NACNST", "NADEPT", "GACSPH", "GADUMY", "GAWEAT", "CABHUT", "GALITE",
    "REDLAMP", "GRENLAMP", "BLUELAMP", "YELWLAMP", "PURPLAMP", "INORANLAMP", "INGRNLMP", "INREDLMP",
    "INBLULMP", "CITY01", "CITY02", "CITY03", "CITY04", "CITY05", "CITY06", "CAHOSP",
    "INGALITE", "INYELWLAMP", "INPURPLAMP", "NEGLAMP", "NEGRED", "TESLA", "NAMISL", "ATESLA",
    "CAARMR", "TSTLAMP", "NAHPAD", "AMMOCRAT", "GAGREEN", "NAYARD", "GASPYSAT", "GAGAP",
    "GTGCAN", "NANRCT", "GAPILL", "NAFLAK", "CAOUTP", "CATHOSP", "CAAIRP", "CAOILD",
    "NACLON", "GAOREP", "CACITY01", "CACITY02", "CACITY03", "CACITY04", "CANEWY01", "CANEWY04",
    "CANEWY05", "CASWST01", "CATECH01", "CATEXS01", "CATEXS02", "CAWASH01", "CAFARM01", "CAFARM02",
    "CALIT01E", "CALIT01N", "CALIT01S", "CALIT01W", "CAMISC01", "CAMISC02", "CAMISC03", "CAMISC04",
    "CAPOL01E", "CAPOL01N", "CAPOL01S", "CAPOL01W", "CASIN01E", "CASIN01N", "CASIN01S", "CASIN01W",
    "CAPARS01", "GAAIRC", "CAFRMA", "CAFRMB", "CAWASH05", "CAWASH04", "CAWASH03", "CAWASH07",
    "CAWASH11", "CAWSH12", "CAWASH14", "CAWASH09", "CAWASH10", "CAWASH13", "CAARMY01", "CAUSFGL",
    "CAWASH08", "CALIT03E", "CALIT03N", "CALIT03S", "CALIT03W", "CALIT02L", "CALIT02R", "CAHSE01",
    "CAWT01", "CATS01", "CABARN02", "CAWA2A", "CAWA2B", "CAWA2C", "CAWA2D", "AMRADR",
    "CAPRS03", "CAGARD01", "CARUS01", "CAMIAM01", "CAEURO01", "CAMIAM02", "CANWY05", "MAYAN",
    "CAEUR1", "CAEUR2", "CAEUR04", "CAMEX01", "CARUS02A", "CARUS02B", "CARUS02C", "CARUS02D",
    "CARUS02E", "CARUS02F", "CANEWY06", "CANEWY07", "CANEWY08", "CAPARS02", "CAPARS08", "CAPARS09",
    "CARUS03", "CANEWY10", "CANEWY11", "CANEWY12", "CANEWY13", "CANEWY14", "CANEWY15", "CANEWY16",
    "CANEWY17", "CANEWY18", "CAPARS04", "CAPARS05", "CAPARS06", "CAPARS07", "CAWASH15", "CAPARS10",
    "CAPARS13", "CAPARS14", "CAGAS01", "CAPARS11", "CAPARS12", "CAFARM06", "CAMIAM04", "NAPSYB",
    "NAPSYA", "CAIND01", "CACOLO01", "CANWY09", "CANWY22", "CANWY23", "CANWY24", "CANWY25",
    "CANWY26", "CATEXS03", "CATEXS04", "CATEXS05", "CARUS02G", "CACHIG04", "CAMIAM03", "CARUS07",
    "CATEXS06", "CATEXS07", "CATEXS08", "CACHIG01", "CACHIG02", "CACHIG03", "CAWASH16", "CAWASH17",
    "CACHIG05", "CAWASH19", "CARUS08", "CARUS09", "CARUS10", "CARUS11", "CANEWY20", "CANEWY21",
    "CARUS04", "CARUS05", "CARUS06", "CAMSC01", "CAMSC02", "CAMSC03", "CAMSC04", "CAMSC05",
    "CAMSC06", "CAMSC07", "CAWASH18", "CAEURO05", "CAPARK01", "CAPARK02", "CAPARK03", "CAHSE02",
    "CAHSE03", "CAHSE04", "CASTRT01", "CASTRT02", "CASTL01", "CASTL02", "CASTL03", "CASTL04",
    "CAHSE05", "CAHSE06", "CAMIAM05", "CAMIAM06", "CAMIAM07", "CAFNCB", "CAFNCW", "CAMEX02",
    "CAMEX03", "CAMEX04", "CAMEX05", "CACHIG06", "CAMSC08", "CAMSC09", "CAARMY02", "CAARMY03",
    "CAARMY04", "TEMMORLAMP", "TEMDAYLAMP", "TEMDUSLAMP", "TEMNITLAMP", "SNOMORLAMP", "SNODAYLAMP", "SNODUSLAMP",
    "SNONITLAMP", "CAKRMW", "CARUFGL", "CAFRFGL", "CAIRSFGL", "CACUFGL", "CASKFGL", "CALBFGL",
    "CAMIAM08", "CAMISC05", "CAMISC06", "CASTL05A", "CASTL05B", "CASTL05C", "CASTL05D", "CASTL05E",
    "CASTL05F", "CASTL05G", "CASTL05H", "CAMSC10", "CAGEFGL", "CAUKFGL", "CAWASH06", "CAMSC11",
    "CAMSC12", "CAMSC13", "CAPOFGL", "CAMSC12A", "CAMOV01", "CAMOV02", "CABUNK01", "CABUNK02",
    "CAFNCP", "CASTRT03", "CASTRT04", "CASTRT05", "NAGATE_B", "GAGATE_B", "NAGATE_A", "GAGATE_A",
    "GACTWR",
};
inline constexpr const char* RA2Units[] = {
    "AMCV", "HARV", "APOC", "HTNK", "SAPC", "CAR", "BUS", "WINI",
    "PICK", "MTNK", "HORV", "TRUCKA", "TRUCKB", "CARRIER", "V3", "ZEP",
    "DRON", "HTK", "DEST", "SUB", "AEGIS", "LCRF", "DRED", "SHAD",
    "SQD", "DLPH", "SMCV", "TNKD", "HOWI", "TTNK", "HIND", "LTNK",
    "CMON", "CMIN", "SREF", "XCOMET", "HYD", "MGTK", "FV", "DeathDummy",
    "VLAD", "DTRUCK", "PROPA", "CONA", "COP", "EUROC", "LIMO", "STANG",
    "SUVB", "SUVW", "TAXI", "PTRUCK", "CRUISE", "TUG", "CDEST", "VISC_LRG",
    "VISC_SML",
};
inline constexpr const char* RA2Infantry[] = {
    "E1", "E2", "SHK", "ENGINEER", "JUMPJET", "GHOST", "YURI", "IVAN",
    "DESO", "DOG", "CIV1", "CIV2", "CIV3", "CTECH", "WEEDGUY", "CLEG",
    "SPY", "CCOMAND", "PTROOP", "CIVAN", "YURIPR", "SNIPE", "COW", "ALL",
    "TANY", "FLAKT", "TERROR", "SENGINEER", "ADOG", "VLADIMIR", "PENTGEN", "PRES",
    "SSRV", "CIVA", "CIVB", "CIVC", "CIVBBP", "CIVBFM", "CIVBF", "CIVBTM",
    "CIVSFM", "CIVSF", "CIVSTM", "POLARB", "JOSH",
};
inline constexpr const char* RA2Aircraft[] = {
    "APACHE", "ORCA", "HORNET", "V3ROCKET", "ASW", "DMISL", "PDPLANE", "BEAG",
    "CARGOPLANE",
};
inline constexpr Registry RA2{RA2Countries, RA2Animations, RA2Weapons, RA2VoxelAnims, RA2SuperWeapons,
    RA2Buildings, RA2Units, RA2Infantry, RA2Aircraft};

// stock YR ini 592b22af 30f9704b
inline constexpr const char* YRCountries[] = {
    "Americans", "Alliance", "French", "Germans", "British", "Africans", "Arabs", "Confederation",
    "Russians", "YuriCountry", "GDI", "Nod", "Neutral", "Special",
};
inline constexpr const char* YRAnimations[] = {
    "TWLT100", "ELECTRO", "H2O_EXP1", "H2O_EXP2", "H2O_EXP3", "PARACH", "PARABOMB", "RING",
    "OLD_001", "PIFF", "PIFFPIFF", "GUNFIRE", "MONEY", "MLTIMISL", "HEALONE", "HEALALL",
    "ARMOR", "CHEMISLE", "CLOAK", "FIREPOWR", "MGUN-N", "MGUN-NE", "MGUN-E", "MGUN-SE",
    "MGUN-S", "MGUN-SW", "MGUN-W", "MGUN-NW", "VETERAN", "REVEAL", "SHROUDX", "GAPOWR_A",
    "GAPOWR_AD", "NARADR_A", "NARADR_AD", "GAWEAP_1", "GAWEAP_2", "GAWEAP_A", "GAWEAP_B", "OLD_002",
    "OLD_003", "GAPILE_A", "OLD_004", "NAPULS_A", "GACTWR_A", "GACTWR_B", "GACTWR_C", "GACTWR_D",
    "OLD_005", "GAWEAP_BD", "NASTLH_A", "NASTLH_AD", "OLD_006", "GACNST_A", "GACNST_AD", "GACNST_B",
    "OLD_007", "OLD_008", "OLD_009", "OLD_010", "OLD_011", "OLD_012", "OLD_013", "NATMPL_A",
    "OLD_014", "OLD_015", "OLD_016", "OLD_017", "GAHPAD_A", "GAHPAD_AD", "GAPOWR_B", "GADEPT_A",
    "GADEPT_AD", "GADEPT_B", "GATECH_A", "GATECH_AD", "OLD_018", "OLD_019", "OLD_020", "OLD_021",
    "OLD_022", "OLD_023", "OLD_024", "OLD_025", "OLD_026", "OLD_027", "OLD_028", "OLD_029",
    "OLD_030", "OLD_031", "NAPOST_A", "NAPOST_AD", "NAPOST_B", "WA01X", "WA02X", "WA03X",
    "WA04X", "WB01X", "WB02X", "WB03X", "WB04X", "WC01X", "WC02X", "WC03X",
    "WC04X", "WD01X", "WD02X", "WD03X", "WD04X", "OLD_032", "GADEPT_D", "GADEPT_DD",
    "GASILO_A", "GASILO_AD", "GASILO_B", "GASILO_BD", "NAPOWR_A", "NAPOWR_AD", "CAHOSP_A", "NAAPWR_A",
    "NAAPWR_AD", "GASPOT_A", "GASPOT_AD", "CTDAM_A", "CTDAM_AD", "TUNTOP01", "TUNTOP02", "TUNTOP03",
    "TUNTOP04", "NTPYRA_A", "NTPYRA_AD", "OLD_033", "PULSBALL", "GAFSDF_A", "OLD_034", "GADPSA_A",
    "OLD_035", "OLD_036", "CAARAY_A", "CAARAY_B", "CAARAY_C", "CAARAY_CD", "CAARAY_D", "CAARAY_DD",
    "GAICBM_A", "OLD_037", "NAHPAD_A", "NAHPAD_AD", "CARYLAND", "DROPLAND", "TWLT026", "TWLT036",
    "TWLT050", "TWLT070", "TWLT070T", "TWLT100I", "S_BANG16", "S_BANG24", "S_BANG34", "S_BANG48",
    "S_BRNL20", "S_BRNL30", "S_BRNL40", "S_BRNL58", "S_CLSN16", "S_CLSN22", "S_CLSN30", "S_CLSN42",
    "S_CLSN58", "S_TUMU22", "S_TUMU30", "S_TUMU42", "S_TUMU60", "RING1", "IONBEAM", "SQDG_N",
    "SQDG_NE", "SQDG_E", "SQDG_SE", "SQDG_S", "SQDG_SW", "SQDG_W", "SQDG_NW", "SQDG",
    "FIRE01", "FIRE02", "FIRE03", "GARADR_A", "GARADR_AD", "NASAM_A", "EMP_FX01", "SMKPUFF",
    "V3TRAIL", "V3TAKOFF", "NUKEANIM", "NUKEBALL", "HTRKPUFF", "IRONFX", "IRONBLST", "WARPIN",
    "WARPOUT", "WARPAWAY", "GAREFNBB", "GAREFNL1", "GAREFNL2", "GAREFNL3", "GAREFNOR", "CAGRD1_A",
    "GAREFNL4", "YAPOWR_A", "YAPOWR_AD", "GAROBO_A", "YACNST_C", "INFDIE", "DBRIS1LG", "DBRIS1SM",
    "DBRIS2LG", "DBRIS2SM", "DBRIS3LG", "DBRIS3SM", "DBRIS4LG", "DBRIS4SM", "DBRIS5LG", "DBRIS5SM",
    "DBRIS6LG", "DBRIS6SM", "DBRIS7LG", "DBRIS7SM", "DBRIS8LG", "DBRIS8SM", "DBRIS9LG", "DBRIS9SM",
    "DBRS10LG", "DBRS10SM", "DEATH_A", "DEATH_B", "DEATH_C", "DEATH_D", "DEATH_E", "DEATH_F",
    "DROPPOD", "DROPPOD2", "FLAMEGUY", "YURIDIE", "NUKEDIE", "EXPLOSML", "EXPLOMED", "EXPLOLRG",
    "XGRYMED1", "XGRYMED2", "XGRYSML1", "XGRYSML2", "OLD_038", "WAKE1", "WAKE2", "BEACON",
    "CHRONOFD", "CHRONOTG", "NUKETO", "NUKEPUFF", "CRYSTAL1", "CRYSTAL2", "CRYSTAL3", "CRYSTAL4",
    "BIGBLUE", "SGRYSMK1", "INVISO", "NAPSIS_A", "NAPSIS_AD", "PSIWARN", "GACNST_BD", "GAYARD_A",
    "OLD_039", "OLD_040", "UCFLASH", "UCELEC", "UCBLOOD", "OLD_041", "GAWEAP_3", "GAWEAP_4",
    "NAWEAP_3", "NAWEAP_4", "OLD_042", "CAOILD_A", "NAREFNL1", "NAREFNL2", "NAREFNL3", "NAREFNL4",
    "NACNST_A", "NACNST_B", "NACNST_C", "NAREFNOR", "NACLON_A", "NANRCT_A", "NATSLA_A", "CHRONOBM",
    "CHRONOAR", "OLD_043", "GACSPH_E", "GACSPH_F", "GACSPH_FD", "GACSPH_G", "GACSPH_H", "GACSPH_HD",
    "CAWSH12A", "CAWSH12D", "OLD_044", "DBRI-WM1", "DBRI-WM2", "DBRI-WM3", "NAMISL_E", "NAMISL_F",
    "NAMISL_G", "NAMISL_H", "CAAIRP_A", "WCCLOUD1", "WCCLOUD2", "WCCLOUD3", "WCLBOLT1", "WCLBOLT3",
    "OLD_045", "EXPLOLB", "CAUSFGL_A", "DBRI-WM4", "DBRI-WM5", "DBRI-WM6", "GAWETH_E", "GAWETH_F",
    "GAWETH_FD", "GAWETH_G", "GAWETH_H", "GAWETH_HD", "NAIRON_A", "TWNK1", "NAYARD_A", "NAYARD_B",
    "NAYARD_C", "NAYARD_D", "CAWS01DM", "NATSLA_B", "NATSLA_BD", "GAPRIS_A", "GAPRIS_AD", "CHRONOSK",
    "CAWA14DM", "OLD_046", "NACNST_BD", "GAWEAP_AD", "GAWEAP_1D", "GAWEAP_2D", "GAWEAP_3D", "GAWEAP_4D",
    "GACSPH_GD", "GAAIRC_A", "GAAIRC_AD", "GAAIRC_B", "GAAIRC_BD", "GAAIRC_C", "GAAIRC_CD", "NAYARD_AD",
    "NAYARD_BD", "NAYARD_CD", "NAYARD_DD", "NATSLA_AD", "CARUS01D", "GACSPH_ED", "NAREFNL1D", "NAREFNL2D",
    "NAREFNL3D", "NAREFNL4D", "NAWEAP_1", "NAWEAP_2", "NAWEAP_1D", "NAWEAP_2D", "NAWEAP_3D", "NAWEAP_4D",
    "NAWEAP_A", "OLD_047", "GAOREP_A", "GAOREP_AD", "CAPARS12D", "CACHIG04D", "OLD_048", "NANRCT_AD",
    "GASPST_A", "GASPST_AD", "NACLON_AD", "CAWSH18A", "NAIRON_AD", "GAPILE_AD", "GAYARD_C", "GAYARD_CD",
    "GAYARD_D", "GAYARD_DD", "GAYARD_AD", "NAPSYA_A", "NAPSYA_AD", "NAPSYB_A", "NAPSYB_AD", "GADEPT_BD",
    "GADEPT_C", "GADEPT_CD", "CAOUTP_A", "CAOUTP_AD", "CAOUTP_B", "CAOUTP_BD", "CAOUTP_C", "CAOUTP_CD",
    "CAOUTP_D", "CAOUTP_DD", "NADEPT_B", "NADEPT_BD", "NADEPT_C1", "NADEPTBB", "NADEPT_C2", "NADEPT_C3",
    "NADEPT_C4", "NADEPT_C5", "NADEPT_C6", "CAMSC06A", "CARUFGL_A", "CAFRFGL_A", "CAIRFGL_A", "CACUFGL_A",
    "CASKFGL_A", "CALBFGL_A", "CAWA19_A", "CAWA19_AD", "CASTL04DM", "CAHOSP_AD", "NACNST_CD", "GAPRIS_B",
    "GAPRIS_BD", "GAGAP_A", "GAGAP_AD", "OLD_049", "BEHIND", "NACNST_AD", "CAGEFGL_A", "CAUKFGL_A",
    "CAPOFGL_A", "NAIRON_F", "NAIRON_FD", "NAIRON_H", "NAIRON_HD", "NAIRON_G", "NAIRON_GD", "NAIRON_E",
    "NAIRON_ED", "CANY04DM", "KTSTLEXP", "DEMTEXP", "GCMUZZLE", "VTEXPLOD", "VTMUZZLE", "CRIVEXP",
    "CRIVEXP2", "TSTIMPCT", "BRRLEXP1", "BRRLEXP2", "GAYARD_S1", "GAYARD_S2", "GAYARD_S3", "MININUKE",
    "CAPR01DM", "NAYARD_S1", "NAYARD_S2", "NAYARD_S3", "NAMISL_ED", "NAMISL_FD", "NAMISL_GD", "NAMISL_HD",
    "GAAIRCBB", "CAWA19_AG", "CAPR11DM", "ARRWDEST", "ARRWN", "ARRWS", "ARRWE", "ARRWW",
    "ARRWNW", "ARRWNE", "ARRWSW", "ARRWSE", "CAMOV01_A", "CAMOV01_AD", "CAMOV02_A", "CAMOV02_AD",
    "CAOILD_F", "CAOILD_AD", "CAOUTP_F", "CAHOSP_F", "CAAIRP_F", "SPEED", "NAYARD_S1D", "NAYARD_S2D",
    "NAYARD_S3D", "GAYARD_S1D", "GAYARD_S2D", "GAYARD_S3D", "CAEAST01DM", "YAPPET_E", "YAPPET_ED", "YAPPET_F",
    "YAPPET_FD", "YAPPET_G", "YAPPET_GD", "YAPPET_H", "YAPPET_HD", "OLD_050", "VIRUSD", "NAINDP_A",
    "NAINDP_AD", "OLD_051", "OLD_052", "YAGRND_A", "YAGRND_AD", "YAGRND_B", "YAGRND_BD", "YAGRND_C",
    "YAGRND_CD", "YAWEAP_1", "YAWEAP_2", "YAWEAP_3", "YAWEAP_4", "YAWEAP_A", "YAWEAP_AD", "NATBNK_A",
    "NATBNK_B", "NATBNK_A2", "NATBNK_B2", "NATBNK_AD", "NATBNK_BD", "NATBNK_A2D", "NATBNK_B2D", "GENDEATH",
    "YAROCK_A", "YABRCK_A", "YAYARD_C", "YAYARD_CD", "YAYARD_A", "YAYARD_AD", "YAYARD_D", "YAYARD_DD",
    "YAYARD_S", "YAYARD_SD", "YAYARD_S2", "YAYARD_S2D", "YAYARD_S3", "YAYARD_S3D", "YAPSYT_A", "YAPSYT_AD",
    "YATECH_A", "YATECH_AD", "YAREFN_A", "SCHPDEPL", "YAGNTC_E", "YAGNTC_ED", "YAGNTC_F", "YAGNTC_FD",
    "YAGNTC_G", "YAGNTC_GD", "YAGNTC_H", "YAGNTC_HD", "YACNST_A", "YACNST_AD", "YACNST_B", "YACNST_BD",
    "CALND6_A", "CALND6_AD", "CATR03DM", "UCCONS", "UCINIT", "CASEAT02_A", "CASEAT02_AD", "MINDANIM",
    "DISKRAY", "PDFXCLD", "PDFXLOC", "OLD_053", "OLD_054", "CAPOWR_A", "CAPOWR_AD", "CALA10_A",
    "CALA10_AD", "CAMACH_F", "OLD_055", "YAGRND_D", "YAGRND_DD", "YACNST_CD", "FORCSHLD", "CATIME_A",
    "INITFIRE", "CDGAS", "CASLAB_A", "YAPOWR_B", "YAPOWR_C", "CASLAB_F", "YAPPET_A", "YAPPET_AD",
    "BRUTDIE", "YAGNTC_P", "YAGNTC_PD", "NANRCT_P", "NANRCT_PD", "YAPOWR_BD", "YAPOWR_CD", "WCLBOLT2",
    "SMOKEY2", "gtpowexp", "tstlexp", "CAWA15DM", "CACH06DM", "YURICNTL", "APMUZZLE", "BBBLELRG",
    "MININUKE - added 11/30", "APOCEXP", "MINDANIMR", "xxxx",
};
inline constexpr const char* YRWeapons[] = {
    "Vulcan2", "NukeCarrier", "Vulcan", "RedEye2", "CoilBolt", "OPCoilBolt", "PrismShot", "PrismSupport",
    "BarrelExplosion", "GrandCannonWeapon", "NukePayload", "FlakWeapon", "HoverMissile", "OilExplosion", "EiffelBolt", "MayanPrism",
    "AGGattling", "AGGattlingE", "AAGattCann", "AAGattlingE", "AGGattling2", "AGGattling2E", "AAGattCann2", "AAGattling2E",
    "AGGattling3", "AGGattling3E", "AAGattCann3", "AAGattling3E", "MultipleMindControlTower", "BlimpBombEffect", "20mmRapid", "20mmRapidE",
    "Maverick", "MaverickE", "HornetBomb", "HornetCollision", "HornetBombE", "ASWBomb", "ASWCollision", "ParaDropWeapon",
    "Maverick2", "Maverick2E", "BlimpBomb", "Maverick3", "Maverick3E", "SpyCameraWeapon", "120mmx", "MammothTusk",
    "120mmxE", "120mm", "120mmE", "105mm", "105mmE", "HornetLauncher", "V3Launcher", "BlimpBombE",
    "DroneJump", "VirtualScanner", "FlakTrackGun", "FlakTrackAAGun", "FlakTrackGunE", "FlakTrackAAGunE", "155mm", "ASWLauncher",
    "155mmE", "SubTorpedo", "SubTorpedoE", "Medusa", "MedusaE", "DredLauncher", "BlackHawkCannon", "BlackHawkCannonE",
    "SquidGrab", "SquidPunch", "SquidGrabE", "SquidPunchE", "SonicZap", "SonicZapE", "SABOT", "SABOTE",
    "HowitzerGun", "TankBolt", "TankBoltE", "ATGUN", "ATGUNE", "Comet", "SuperComet", "CometFragment",
    "TeslaFragment", "SuperCometFragment", "FlakWeaponE", "MirageGun", "MirageGunE", "CRNuke", "HoverMissileE", "RepairBullet",
    "CRM60", "CRFlakGuyGun", "CRMP5", "AWPE", "CRElectricBolt", "CRMindControl", "CRRadBeamWeapon", "CRNeutronRifle",
    "CRTerrorBomb", "CowShot", "CRPsychicJab", "CRVirusGun", "CRSuperMindBlast", "CRMissileLauncher", "DefaultDeathWeapon", "Demobomb",
    "AAGattling", "AAGattling2", "AAGattling3", "MagneticBeam", "MagneShake", "MagneticBeamE", "ChaosAttack", "BoomerTorpedo",
    "CruiseLauncher", "BoomerTorpedoE", "160mm", "160mmE", "MultipleMindControlTank", "DiskLaser", "DiskDrain", "DiskLaserE",
    "Robogun", "M60", "Para", "M60E", "ParaE", "UCPara", "UCElitePara", "M1Carbine",
    "M1CarbineE", "UCM1Carbine", "UCEliteM1Carbine", "ElectricBolt", "AssaultBolt", "ElectricBoltE", "DefuseKit", "20mm",
    "20mmE", "MP5", "Sapper", "MP5E", "MindControl", "PsiWave", "IvanBomber", "IvanBomberE",
    "RadBeamWeapon", "RadEruptionWeapon", "RadBeamWeaponE", "BadTeeth", "Pistola", "V3Cluster", "NeutronRifle", "NeutronRifleE",
    "MakeupKit", "ChronoMP5", "FakeC4", "ChronoMP5E", "MindControlE", "SuperMindControl", "SuperPsiWave", "AWP",
    "AlligatorBite", "DoublePistols", "DoublePistolsE", "FlakGuyGun", "FlakGuyAAGun", "FlakGuyGunE", "FlakGuyAAGunE", "TerrorBomb",
    "GoodTeeth", "BearBite", "ChimpBite", "MissileLauncher", "MissileLauncherE", "PsychicJab", "PsychicJabE", "UCPsychicJab",
    "UCElitePsychicJab", "AKM", "Flare", "AKME", "Punch", "Smash", "PunchE", "SmashE",
    "Virusgun", "VirusgunE", "CLINTGUN", "TERMIGUN", "STALGUN", "STALGREN", "Mummypunch", "Mummysmash",
    "Lunarlaser", "TRexInfBite", "TRexBite", "SHOVEL",
};
inline constexpr const char* YRVoxelAnims[] = {
    "PIECE", "TIRE", "GASTANK", "SONICTURRET", "4TNKTURRET", "CRYSTAL01", "CRYSTAL02", "METEOR01",
    "METEOR02", "PEBBLE",
};
inline constexpr const char* YRSuperWeapons[] = {
    "NukeSpecial", "IronCurtainSpecial", "LightningStormSpecial", "ChronoSphereSpecial", "ChronoWarpSpecial", "ParaDropSpecial", "AmericanParaDropSpecial", "PsychicDominatorSpecial",
    "SpyPlaneSpecial", "GeneticConverterSpecial", "ForceShieldSpecial", "PsychicRevealSpecial",
};
inline constexpr const char* YRBuildings[] = {
    "GAPOWR", "GAREFN", "GACNST", "GAPILE", "GASAND", "GADEPT", "GATECH", "GAWEAP",
    "CALAB", "NAPOWR", "NATECH", "NAHAND", "GAWALL", "NARADR", "NAWEAP", "NAREFN",
    "NAWALL", "CAHSE07", "NAPSIS", "CASYDN01", "NALASR", "NASAM", "CASYDN02", "GAYARD",
    "NAIRON", "NACNST", "NADEPT", "GACSPH", "GADUMY", "GAWEAT", "CABHUT", "GALITE",
    "REDLAMP", "GRENLAMP", "BLUELAMP", "YELWLAMP", "PURPLAMP", "INORANLAMP", "INGRNLMP", "INREDLMP",
    "INBLULMP", "CITY01", "CITY02", "CITY03", "CITY04", "CITY05", "CITY06", "CAHOSP",
    "INGALITE", "INYELWLAMP", "INPURPLAMP", "NEGLAMP", "NEGRED", "TESLA", "NAMISL", "ATESLA",
    "CAMACH", "TSTLAMP", "CASYDN03", "AMMOCRAT", "GAGREEN", "NAYARD", "GASPYSAT", "GAGAP",
    "GTGCAN", "NANRCT", "GAPILL", "NAFLAK", "CAOUTP", "CATHOSP", "CAAIRP", "CAOILD",
    "NACLON", "GAOREP", "CACITY01", "CACITY02", "CACITY03", "CACITY04", "CANEWY01", "CANEWY04",
    "CANEWY05", "CASWST01", "CATECH01", "CATEXS01", "CATEXS02", "CAWASH01", "CAFARM01", "CAFARM02",
    "CALIT01E", "CALIT01N", "CALIT01S", "CALIT01W", "CAMISC01", "CAMISC02", "CAMISC03", "CAMISC04",
    "CAPOL01E", "CAPOL01N", "CAPOL01S", "CAPOL01W", "CASIN01E", "CASIN01N", "CASIN01S", "CASIN01W",
    "CAPARS01", "GAAIRC", "CAFRMA", "CAFRMB", "CAWASH05", "CAWASH04", "CAWASH03", "CAWASH07",
    "CAWASH11", "CAWSH12", "CAWASH14", "CAWASH09", "CAWASH10", "CAWASH13", "CAARMY01", "CAUSFGL",
    "CAWASH08", "CALIT03E", "CALIT03N", "CALIT03S", "CALIT03W", "CALIT02L", "CALIT02R", "CAHSE01",
    "CAWT01", "CATS01", "CABARN02", "CAWA2A", "CAWA2B", "CAWA2C", "CAWA2D", "AMRADR",
    "CAPRS03", "CAGARD01", "CARUS01", "CAMIAM01", "CATRAN01", "CAMIAM02", "CANWY05", "MAYAN",
    "CAEUR1", "CAEUR2", "CAEUR04", "CAMEX01", "CARUS02A", "CARUS02B", "CARUS02C", "CARUS02D",
    "CARUS02E", "CARUS02F", "CANEWY06", "CANEWY07", "CANEWY08", "CAPARS02", "CAPARS08", "CAPARS09",
    "CARUS03", "CANEWY10", "CANEWY11", "CANEWY12", "CANEWY13", "CANEWY14", "CANEWY15", "CANEWY16",
    "CANEWY17", "CANEWY18", "CAPARS04", "CAPARS05", "CAPARS06", "CAPARS07", "CAWASH15", "CAPARS10",
    "CAPARS13", "CAPARS14", "CAGAS01", "CAPARS11", "CAPARS12", "CAFARM06", "CAMIAM04", "NAPSYB",
    "NAPSYA", "CAIND01", "CACOLO01", "CANWY09", "CANWY22", "CANWY23", "CANWY24", "CANWY25",
    "CANWY26", "CATEXS03", "CATEXS04", "CATEXS05", "CARUS02G", "CACHIG04", "CAMIAM03", "CARUS07",
    "CATEXS06", "CATEXS07", "CATEXS08", "CACHIG01", "CACHIG02", "CACHIG03", "CAWASH16", "CAWASH17",
    "CACHIG05", "CAWASH19", "CARUS08", "CARUS09", "CARUS10", "CARUS11", "CANEWY20", "CANEWY21",
    "CARUS04", "CARUS05", "CARUS06", "CAMSC01", "CAMSC02", "CAMSC03", "CAMSC04", "CAMSC05",
    "CAMSC06", "CAMSC07", "CAWASH18", "CAEURO05", "CAPARK01", "CAPARK02", "CAPARK03", "CAHSE02",
    "CAHSE03", "CAHSE04", "CASTRT01", "CASTRT02", "CASTL01", "CASTL02", "CASTL03", "CASTL04",
    "CAHSE05", "CAHSE06", "CAMIAM05", "CAMIAM06", "CAMIAM07", "CAFNCB", "CAFNCW", "CAMEX02",
    "CAMEX03", "CAMEX04", "CAMEX05", "CACHIG06", "CAMSC08", "CAMSC09", "CAARMY02", "CAARMY03",
    "CAARMY04", "TEMMORLAMP", "TEMDAYLAMP", "TEMDUSLAMP", "TEMNITLAMP", "SNOMORLAMP", "SNODAYLAMP", "SNODUSLAMP",
    "SNONITLAMP", "CAKRMW", "CARUFGL", "CAFRFGL", "CATRAN02", "CACUFGL", "CASKFGL", "CALBFGL",
    "CAMIAM08", "CAMISC05", "CAMISC06", "CASTL05A", "CASTL05B", "CASTL05C", "CASTL05D", "CASTL05E",
    "CASTL05F", "CASTL05G", "CASTL05H", "CAMSC10", "CAGEFGL", "CAUKFGL", "CAWASH06", "CAMSC11",
    "CAMSC12", "CAMSC13", "CAPOFGL", "CAMSC12A", "CAMOV01", "CAMOV02", "CABUNK01", "CABUNK02",
    "CAFNCP", "CASTRT03", "CASTRT04", "CASTRT05", "YACNST", "YAPOWR", "YABRCK", "YAWEAP",
    "YAYARD", "YADEPT", "YATECH", "GAFWLL", "YAGGUN", "YAPSYT", "NAINDP", "YAGRND",
    "YAGNTC", "CASLAB", "CATIME", "YAPPET", "CALOND04", "CALOND05", "CALOND06", "CAMOON01",
    "CATRAN03", "CAEAST01", "CAEGYP01", "CAEGYP02", "CAEGYP03", "CALA01", "CALA02", "CALA03",
    "CALA04", "CALA05", "CALOND01", "CALOND02", "CALOND03", "CAMORR01", "CAMORR02", "CAMORR03",
    "CASANF01", "CASANF02", "CASANF03", "CASANF04", "CASANF05", "CASEAT01", "NATBNK", "GAGATE_A",
    "CASANF09", "CASANF10", "CASANF11", "CASANF12", "CASANF13", "CASANF14", "CASANF06", "CASANF07",
    "CASANF08", "CASEAT02", "YACOMD", "YAPPPT", "GAROBO", "YAREFN", "YAROCK", "NABNKR",
    "CASANF15", "CASANF16", "CASANF17", "CASANF18", "CASIN03E", "CASIN03S", "CAURB01", "CAURB02",
    "CAURB03", "CAPOWR", "CALA07", "CAEGYP06", "CALA08", "CAEAST02", "CABARR01", "CABARR02",
    "CAMORR04", "CAMORR05", "CALA09", "CAEGYP04", "CAEGYP05", "CALA06", "CAMORR06", "CAMORR07",
    "CAMORR08", "CAMORR09", "CAMORR10", "CATIME01", "CATIME02", "CALA10", "CALA11", "CALA12",
    "CALA13", "CAPARK04", "CAPARK05", "CAPARK06", "CALA14", "CALA15", "CABUNK03", "CABUNK04",
    "CALUNR01", "CALUNR02",
};
inline constexpr const char* YRUnits[] = {
    "AMCV", "HARV", "APOC", "HTNK", "SAPC", "CAR", "BUS", "WINI",
    "PICK", "MTNK", "HORV", "TRUCKA", "TRUCKB", "CARRIER", "V3", "ZEP",
    "DRON", "HTK", "DEST", "SUB", "AEGIS", "LCRF", "DRED", "SHAD",
    "SQD", "DLPH", "SMCV", "TNKD", "HOWI", "TTNK", "HIND", "LTNK",
    "CMON", "CMIN", "SREF", "XCOMET", "HYD", "MGTK", "FV", "DeathDummy",
    "VLAD", "DTRUCK", "PROPA", "CONA", "COP", "EUROC", "LIMO", "STANG",
    "SUVB", "SUVW", "TAXI", "PTRUCK", "CRUISE", "TUG", "CDEST", "YHVR",
    "PCV", "SMIN", "SMON", "YCAB", "YTNK", "BFRT", "TELE", "CAOS",
    "DDBX", "BCAB", "BSUB", "SCHP", "JEEP", "MIND", "DISK", "UTNK",
    "ROBO", "YDUM", "SCHD", "DOLY", "CBLC", "FTRK", "AMBU", "CIVP",
    "VISC_LRG", "VISC_SML",
};
inline constexpr const char* YRInfantry[] = {
    "E1", "E2", "SHK", "ENGINEER", "JUMPJET", "GHOST", "YURI", "IVAN",
    "DESO", "DOG", "CIV1", "CIV2", "CIV3", "CTECH", "WEEDGUY", "CLEG",
    "SPY", "CCOMAND", "PTROOP", "CIVAN", "YURIPR", "SNIPE", "COW", "ALL",
    "TANY", "FLAKT", "TERROR", "SENGINEER", "ADOG", "VLADIMIR", "PENTGEN", "PRES",
    "SSRV", "CIVA", "CIVB", "CIVC", "CIVBBP", "CIVBFM", "CIVBF", "CIVBTM",
    "CIVSFM", "CIVSF", "CIVSTM", "POLARB", "JOSH", "YENGINEER", "GGI", "INIT",
    "BORIS", "BRUTE", "VIRUS", "CLNT", "ARND", "STLN", "CAML", "EINS",
    "MUMY", "RMNV", "LUNR", "DNOA", "DNOB", "SLAV", "WWLF", "YDOG",
    "YADOG",
};
inline constexpr const char* YRAircraft[] = {
    "APACHE", "ORCA", "HORNET", "V3ROCKET", "ASW", "DMISL", "PDPLANE", "BEAG",
    "CARGOPLANE", "BPLN", "SPYP", "CMISL",
};
inline constexpr Registry YR{YRCountries, YRAnimations, YRWeapons, YRVoxelAnims, YRSuperWeapons,
    YRBuildings, YRUnits, YRInfantry, YRAircraft};

// Use the parsed map ID, never a filename or the presence of an Official flag.
constexpr const char *Detect(unsigned id)
{
    switch (id) {
    case 0x12b317dcu: // ALL01T.MAP
    case 0xe11f3544u: // ALL02S.MAP
    case 0xbddbe1a6u: // ALL03U.MAP
    case 0x256a0dfeu: // ALL04U.MAP
    case 0xf10680c8u: // ALL05S.MAP
    case 0x23fe0680u: // ALL06U.MAP
    case 0x8053fdfau: // ALL07T.MAP
    case 0x292059b0u: // ALL08U.MAP
    case 0xc2a33a2bu: // ALL09T.MAP
    case 0x56c9b57au: // ALL10S.MAP
    case 0xebf5829bu: // ALL11T.MAP
    case 0xaf8f9d3cu: // ALL12S.MAP
    case 0x237be065u: // SOV01T.MAP
    case 0x922d5cd8u: // SOV02T.MAP
    case 0x03a3a1deu: // SOV03U.MAP
    case 0x7445f8c5u: // SOV04S.MAP
    case 0x497ba14fu: // SOV05U.MAP
    case 0x887e0c51u: // SOV06T.MAP
    case 0xa11c353eu: // SOV07S.MAP
    case 0x9ecca041u: // SOV08U.MAP
    case 0x76215ec2u: // SOV09T.MAP
    case 0x49927b36u: // SOV09U.MAP
    case 0xbf9f15deu: // SOV10T.MAP
    case 0xb05d3eceu: // SOV11S.MAP
    case 0x6ebbae5fu: // SOV12S.MAP
    case 0x63f990b0u: // TRN01T.MAP
    case 0xf14e4464u: // TRN02T.MAP
        return "RA2";
    case 0x72875b51u: // ALL01UMD.MAP
    case 0x828a62afu: // ALL02UMD.MAP (base)
    case 0x952bdbeau: // ALL02UMD.MAP
    case 0x38147917u: // ALL03UMD.MAP
    case 0x23dc2b17u: // ALL04DMD.MAP
    case 0xdcc3040du: // ALL05UMD.MAP
    case 0xd914abbau: // ALL06UMD.MAP
    case 0xbd9a3a65u: // ALL07SMD.MAP
    case 0x56455477u: // SOV01UMD.MAP
    case 0x5bdb269du: // SOV02SMD.MAP
    case 0xb18d8ac0u: // SOV03UMD.MAP
    case 0x31ac9379u: // SOV04DMD.MAP
    case 0x36401179u: // SOV05UMD.MAP
    case 0xbb240c3bu: // SOV06LMD.MAP
    case 0xa44584b5u: // SOV07TMD.MAP
        return "YR";
    default: return "";
    }
}
}
