/* Generated per-action entries. Missing cells use the group recovery, never a wildcard. */
typedef void (*Action)(U);
extern void act_idle_0(U);
extern void act_idle_2(U);
extern void act_idle_end(U);
extern void act_idle_1(U);
extern void act_idle_3(U);
static Action const idle_plan[256]={
 [0]=act_idle_0,
 [1]=act_idle_1,
 [2]=act_idle_2,
 [3]=act_idle_3,
};
extern void act_travel_21(U);
extern void act_travel_1(U);
extern void act_travel_2(U);
extern void act_travel_3(U);
extern void act_travel_4(U);
extern void act_travel_5(U);
extern void act_travel_end(U);
extern void act_travel_7(U);
extern void act_travel_8(U);
extern void act_travel_9(U);
extern void act_travel_10(U);
extern void act_travel_11(U);
extern void act_travel_12(U);
extern void act_travel_13(U);
extern void act_travel_14(U);
extern void act_travel_26(U);
extern void act_travel_27(U);
extern void act_travel_28(U);
extern void act_travel_29(U);
extern void act_travel_30(U);
extern void act_travel_35(U);
extern void act_travel_36(U);
extern void act_travel_37(U);
extern void act_travel_38(U);
extern void act_travel_39(U);
extern void act_travel_254(U);
extern void act_travel_255(U);
static Action const travel_plan[256]={
 [1]=act_travel_1,
 [2]=act_travel_2,
 [3]=act_travel_3,
 [4]=act_travel_4,
 [5]=act_travel_5,
 [7]=act_travel_7,
 [8]=act_travel_8,
 [9]=act_travel_9,
 [10]=act_travel_10,
 [11]=act_travel_11,
 [12]=act_travel_12,
 [13]=act_travel_13,
 [14]=act_travel_14,
 [21]=act_travel_21,
 [26]=act_travel_26,
 [27]=act_travel_27,
 [28]=act_travel_28,
 [29]=act_travel_29,
 [30]=act_travel_30,
 [33]=act_travel_21,
 [35]=act_travel_35,
 [36]=act_travel_36,
 [37]=act_travel_37,
 [38]=act_travel_38,
 [39]=act_travel_39,
 [254]=act_travel_254,
 [255]=act_travel_255,
};
extern void act_turn_56(U);
extern void act_turn_57(U);
extern void act_turn_58(U);
extern void act_turn_59(U);
extern void act_turn_0(U);
extern void act_turn_1(U);
extern void act_turn_2(U);
extern void act_turn_5(U);
extern void act_turn_6(U);
extern void act_turn_10(U);
extern void act_turn_11(U);
extern void act_turn_12(U);
extern void act_turn_13(U);
extern void act_turn_20(U);
extern void act_turn_21(U);
extern void act_turn_23(U);
extern void act_turn_24(U);
extern void act_turn_25(U);
extern void act_turn_26(U);
extern void act_turn_27(U);
extern void act_turn_32(U);
extern void act_turn_33(U);
extern void act_turn_35(U);
extern void act_turn_37(U);
extern void act_turn_40(U);
extern void act_turn_44(U);
extern void act_turn_45(U);
extern void act_turn_46(U);
extern void act_turn_47(U);
extern void act_turn_49(U);
extern void act_turn_50(U);
extern void act_turn_55(U);
extern void act_turn_66(U);
extern void act_turn_68(U);
extern void act_turn_71(U);
extern void act_turn_74(U);
extern void act_turn_75(U);
extern void act_turn_77(U);
extern void act_turn_79(U);
extern void act_turn_80(U);
extern void act_turn_81(U);
extern void act_turn_251(U);
extern void act_turn_252(U);
extern void act_turn_254(U);
extern void act_turn_255(U);
extern void act_turn_3(U);
extern void act_turn_4(U);
extern void act_turn_8(U);
extern void act_turn_7(U);
extern void act_turn_9(U);
extern void act_turn_14(U);
extern void act_turn_15(U);
extern void act_turn_16(U);
extern void act_turn_17(U);
extern void act_turn_end(U);
extern void act_turn_22(U);
extern void act_turn_30(U);
extern void act_turn_31(U);
extern void act_turn_34(U);
extern void act_turn_36(U);
extern void act_turn_38(U);
extern void act_turn_39(U);
extern void act_turn_43(U);
extern void act_turn_48(U);
extern void act_turn_51(U);
extern void act_turn_52(U);
extern void act_turn_53(U);
extern void act_turn_54(U);
extern void act_turn_60(U);
extern void act_turn_61(U);
extern void act_turn_62(U);
extern void act_turn_63(U);
extern void act_turn_64(U);
extern void act_turn_65(U);
extern void act_turn_67(U);
extern void act_turn_69(U);
extern void act_turn_70(U);
extern void act_turn_72(U);
extern void act_turn_73(U);
extern void act_turn_76(U);
extern void act_turn_78(U);
extern void act_turn_253(U);
static Action const turn_plan[256]={
 [0]=act_turn_0,
 [1]=act_turn_1,
 [2]=act_turn_2,
 [3]=act_turn_3,
 [4]=act_turn_4,
 [5]=act_turn_5,
 [6]=act_turn_6,
 [7]=act_turn_7,
 [8]=act_turn_8,
 [9]=act_turn_9,
 [10]=act_turn_10,
 [11]=act_turn_11,
 [12]=act_turn_12,
 [13]=act_turn_13,
 [14]=act_turn_14,
 [15]=act_turn_15,
 [16]=act_turn_16,
 [17]=act_turn_17,
 [20]=act_turn_20,
 [21]=act_turn_21,
 [22]=act_turn_22,
 [23]=act_turn_23,
 [24]=act_turn_24,
 [25]=act_turn_25,
 [26]=act_turn_26,
 [27]=act_turn_27,
 [30]=act_turn_30,
 [31]=act_turn_31,
 [32]=act_turn_32,
 [33]=act_turn_33,
 [34]=act_turn_34,
 [35]=act_turn_35,
 [36]=act_turn_36,
 [37]=act_turn_37,
 [38]=act_turn_38,
 [39]=act_turn_39,
 [40]=act_turn_40,
 [43]=act_turn_43,
 [44]=act_turn_44,
 [45]=act_turn_45,
 [46]=act_turn_46,
 [47]=act_turn_47,
 [48]=act_turn_48,
 [49]=act_turn_49,
 [50]=act_turn_50,
 [51]=act_turn_51,
 [52]=act_turn_52,
 [53]=act_turn_53,
 [54]=act_turn_54,
 [55]=act_turn_55,
 [56]=act_turn_56,
 [57]=act_turn_57,
 [58]=act_turn_58,
 [59]=act_turn_59,
 [60]=act_turn_60,
 [61]=act_turn_61,
 [62]=act_turn_62,
 [63]=act_turn_63,
 [64]=act_turn_64,
 [65]=act_turn_65,
 [66]=act_turn_66,
 [67]=act_turn_67,
 [68]=act_turn_68,
 [69]=act_turn_69,
 [70]=act_turn_70,
 [71]=act_turn_71,
 [72]=act_turn_72,
 [73]=act_turn_73,
 [74]=act_turn_74,
 [75]=act_turn_75,
 [76]=act_turn_76,
 [77]=act_turn_77,
 [78]=act_turn_78,
 [79]=act_turn_79,
 [80]=act_turn_80,
 [81]=act_turn_81,
 [82]=act_turn_56,
 [83]=act_turn_58,
 [84]=act_turn_57,
 [85]=act_turn_59,
 [251]=act_turn_251,
 [252]=act_turn_252,
 [253]=act_turn_253,
 [254]=act_turn_254,
 [255]=act_turn_255,
};
extern void act_air_0(U);
extern void act_air_end(U);
extern void act_air_1(U);
extern void act_air_2(U);
extern void act_air_3(U);
extern void act_air_4(U);
extern void act_air_5(U);
extern void act_air_6(U);
extern void act_air_7(U);
extern void act_air_8(U);
extern void act_air_9(U);
extern void act_air_10(U);
extern void act_air_11(U);
extern void act_air_12(U);
extern void act_air_13(U);
extern void act_air_14(U);
extern void act_air_16(U);
extern void act_air_15(U);
static Action const air_plan[256]={
 [0]=act_air_0,
 [1]=act_air_1,
 [2]=act_air_2,
 [3]=act_air_3,
 [4]=act_air_4,
 [5]=act_air_5,
 [6]=act_air_6,
 [7]=act_air_7,
 [8]=act_air_8,
 [9]=act_air_9,
 [10]=act_air_10,
 [11]=act_air_11,
 [12]=act_air_12,
 [13]=act_air_13,
 [14]=act_air_14,
 [15]=act_air_15,
 [16]=act_air_16,
};
extern void act_attack_60(U);
extern void act_attack_75(U);
extern void act_attack_78(U);
extern void act_attack_105(U);
extern void act_attack_63(U);
extern void act_attack_66(U);
extern void act_attack_69(U);
extern void act_attack_72(U);
extern void act_attack_81(U);
extern void act_attack_102(U);
extern void act_attack_13(U);
extern void act_attack_14(U);
extern void act_attack_15(U);
extern void act_attack_40(U);
extern void act_attack_41(U);
extern void act_attack_42(U);
extern void act_attack_45(U);
extern void act_attack_46(U);
extern void act_attack_47(U);
extern void act_attack_85(U);
extern void act_attack_91(U);
extern void act_attack_112(U);
extern void act_attack_115(U);
extern void act_attack_120(U);
extern void act_attack_121(U);
extern void act_attack_2(U);
extern void act_attack_8(U);
extern void act_attack_12(U);
extern void act_attack_43(U);
extern void act_attack_44(U);
extern void act_attack_48(U);
extern void act_attack_49(U);
extern void act_attack_84(U);
extern void act_attack_90(U);
extern void act_attack_96(U);
extern void act_attack_97(U);
extern void act_attack_108(U);
extern void act_attack_119(U);
extern void act_attack_122(U);
extern void act_attack_27(U);
extern void act_attack_29(U);
extern void act_attack_89(U);
extern void act_attack_95(U);
extern void act_attack_100(U);
extern void act_attack_101(U);
extern void act_attack_109(U);
extern void act_attack_111(U);
extern void act_attack_113(U);
extern void act_attack_132(U);
extern void act_attack_135(U);
extern void act_attack_136(U);
extern void act_attack_223(U);
extern void act_attack_226(U);
extern void act_attack_227(U);
extern void act_attack_230(U);
extern void act_attack_231(U);
extern void act_attack_232(U);
extern void act_attack_233(U);
extern void act_attack_236(U);
extern void act_attack_237(U);
extern void act_attack_241(U);
extern void act_attack_242(U);
extern void act_attack_244(U);
extern void act_attack_245(U);
extern void act_attack_246(U);
extern void act_attack_254(U);
extern void act_attack_255(U);
extern void act_attack_1(U);
extern void act_attack_3(U);
extern void act_attack_end(U);
extern void act_attack_25(U);
extern void act_attack_26(U);
extern void act_attack_28(U);
extern void act_attack_30(U);
extern void act_attack_88(U);
extern void act_attack_94(U);
extern void act_attack_110(U);
extern void act_attack_130(U);
extern void act_attack_131(U);
extern void act_attack_133(U);
extern void act_attack_134(U);
extern void act_attack_224(U);
extern void act_attack_225(U);
extern void act_attack_228(U);
extern void act_attack_229(U);
extern void act_attack_234(U);
extern void act_attack_235(U);
extern void act_attack_238(U);
extern void act_attack_239(U);
extern void act_attack_240(U);
extern void act_attack_243(U);
extern void act_attack_247(U);
extern void act_attack_248(U);
extern void act_attack_252(U);
static Action const attack_plan[256]={
 [1]=act_attack_1,
 [2]=act_attack_2,
 [3]=act_attack_3,
 [8]=act_attack_8,
 [9]=act_attack_8,
 [12]=act_attack_12,
 [13]=act_attack_13,
 [14]=act_attack_14,
 [15]=act_attack_15,
 [16]=act_attack_12,
 [17]=act_attack_13,
 [18]=act_attack_14,
 [19]=act_attack_15,
 [25]=act_attack_25,
 [26]=act_attack_26,
 [27]=act_attack_27,
 [28]=act_attack_28,
 [29]=act_attack_29,
 [30]=act_attack_30,
 [40]=act_attack_40,
 [41]=act_attack_41,
 [42]=act_attack_42,
 [43]=act_attack_43,
 [44]=act_attack_44,
 [45]=act_attack_45,
 [46]=act_attack_46,
 [47]=act_attack_47,
 [48]=act_attack_48,
 [49]=act_attack_49,
 [50]=act_attack_40,
 [51]=act_attack_41,
 [52]=act_attack_42,
 [53]=act_attack_43,
 [54]=act_attack_44,
 [55]=act_attack_45,
 [56]=act_attack_46,
 [57]=act_attack_47,
 [58]=act_attack_48,
 [59]=act_attack_49,
 [60]=act_attack_60,
 [61]=act_attack_60,
 [62]=act_attack_60,
 [63]=act_attack_63,
 [64]=act_attack_63,
 [65]=act_attack_63,
 [66]=act_attack_66,
 [67]=act_attack_66,
 [68]=act_attack_66,
 [69]=act_attack_69,
 [70]=act_attack_69,
 [71]=act_attack_69,
 [72]=act_attack_72,
 [73]=act_attack_72,
 [74]=act_attack_72,
 [75]=act_attack_75,
 [76]=act_attack_75,
 [77]=act_attack_75,
 [78]=act_attack_78,
 [79]=act_attack_78,
 [80]=act_attack_78,
 [81]=act_attack_81,
 [82]=act_attack_81,
 [83]=act_attack_81,
 [84]=act_attack_84,
 [85]=act_attack_85,
 [86]=act_attack_84,
 [87]=act_attack_85,
 [88]=act_attack_88,
 [89]=act_attack_89,
 [90]=act_attack_90,
 [91]=act_attack_91,
 [92]=act_attack_90,
 [93]=act_attack_91,
 [94]=act_attack_94,
 [95]=act_attack_95,
 [96]=act_attack_96,
 [97]=act_attack_97,
 [98]=act_attack_96,
 [99]=act_attack_97,
 [100]=act_attack_100,
 [101]=act_attack_101,
 [102]=act_attack_102,
 [103]=act_attack_102,
 [104]=act_attack_102,
 [105]=act_attack_105,
 [106]=act_attack_105,
 [107]=act_attack_105,
 [108]=act_attack_108,
 [109]=act_attack_109,
 [110]=act_attack_110,
 [111]=act_attack_111,
 [112]=act_attack_112,
 [113]=act_attack_113,
 [115]=act_attack_115,
 [116]=act_attack_115,
 [119]=act_attack_119,
 [120]=act_attack_120,
 [121]=act_attack_121,
 [122]=act_attack_122,
 [123]=act_attack_119,
 [124]=act_attack_120,
 [125]=act_attack_121,
 [126]=act_attack_122,
 [130]=act_attack_130,
 [131]=act_attack_131,
 [132]=act_attack_132,
 [133]=act_attack_133,
 [134]=act_attack_134,
 [135]=act_attack_135,
 [136]=act_attack_136,
 [223]=act_attack_223,
 [224]=act_attack_224,
 [225]=act_attack_225,
 [226]=act_attack_226,
 [227]=act_attack_227,
 [228]=act_attack_228,
 [229]=act_attack_229,
 [230]=act_attack_230,
 [231]=act_attack_231,
 [232]=act_attack_232,
 [233]=act_attack_233,
 [234]=act_attack_234,
 [235]=act_attack_235,
 [236]=act_attack_236,
 [237]=act_attack_237,
 [238]=act_attack_238,
 [239]=act_attack_239,
 [240]=act_attack_240,
 [241]=act_attack_241,
 [242]=act_attack_242,
 [243]=act_attack_243,
 [244]=act_attack_244,
 [245]=act_attack_245,
 [246]=act_attack_246,
 [247]=act_attack_247,
 [248]=act_attack_248,
 [249]=act_attack_2,
 [250]=act_attack_108,
 [251]=act_attack_112,
 [252]=act_attack_252,
 [254]=act_attack_254,
 [255]=act_attack_255,
};
extern void act_reaction_7(U);
extern void act_reaction_8(U);
extern void act_reaction_20(U);
extern void act_reaction_30(U);
extern void act_reaction_31(U);
extern void act_reaction_32(U);
extern void act_reaction_43(U);
extern void act_reaction_68(U);
extern void act_reaction_69(U);
extern void act_reaction_76(U);
extern void act_reaction_82(U);
extern void act_reaction_83(U);
extern void act_reaction_95(U);
extern void act_reaction_96(U);
extern void act_reaction_98(U);
extern void act_reaction_99(U);
extern void act_reaction_100(U);
extern void act_reaction_101(U);
extern void act_reaction_102(U);
extern void act_reaction_112(U);
extern void act_reaction_114(U);
extern void act_reaction_150(U);
extern void act_reaction_161(U);
extern void act_reaction_171(U);
extern void act_reaction_187(U);
extern void act_reaction_188(U);
extern void act_reaction_189(U);
extern void act_reaction_190(U);
extern void act_reaction_end(U);
extern void act_reaction_27(U);
extern void act_reaction_29(U);
extern void act_reaction_37(U);
extern void act_reaction_42(U);
extern void act_reaction_89(U);
extern void act_reaction_90(U);
extern void act_reaction_97(U);
extern void act_reaction_105(U);
extern void act_reaction_110(U);
extern void act_reaction_148(U);
extern void act_reaction_155(U);
extern void act_reaction_167(U);
extern void act_reaction_169(U);
extern void act_reaction_173(U);
extern void act_reaction_197(U);
static Action const reaction_plan[256]={
 [7]=act_reaction_7,
 [8]=act_reaction_8,
 [20]=act_reaction_20,
 [27]=act_reaction_27,
 [29]=act_reaction_29,
 [30]=act_reaction_30,
 [31]=act_reaction_31,
 [32]=act_reaction_32,
 [37]=act_reaction_37,
 [42]=act_reaction_42,
 [43]=act_reaction_43,
 [68]=act_reaction_68,
 [69]=act_reaction_69,
 [76]=act_reaction_76,
 [82]=act_reaction_82,
 [83]=act_reaction_83,
 [89]=act_reaction_89,
 [90]=act_reaction_90,
 [95]=act_reaction_95,
 [96]=act_reaction_96,
 [97]=act_reaction_97,
 [98]=act_reaction_98,
 [99]=act_reaction_99,
 [100]=act_reaction_100,
 [101]=act_reaction_101,
 [102]=act_reaction_102,
 [105]=act_reaction_105,
 [110]=act_reaction_110,
 [112]=act_reaction_112,
 [114]=act_reaction_114,
 [148]=act_reaction_148,
 [150]=act_reaction_150,
 [155]=act_reaction_155,
 [161]=act_reaction_161,
 [167]=act_reaction_167,
 [169]=act_reaction_169,
 [171]=act_reaction_171,
 [173]=act_reaction_173,
 [187]=act_reaction_187,
 [188]=act_reaction_188,
 [189]=act_reaction_189,
 [190]=act_reaction_190,
 [197]=act_reaction_197,
};
extern void act_death_0(U);
extern void act_death_1(U);
extern void act_death_end(U);
extern void act_death_7(U);
extern void act_death_16(U);
extern void act_death_18(U);
static Action const death_plan[256]={
 [0]=act_death_0,
 [1]=act_death_1,
 [7]=act_death_7,
 [16]=act_death_16,
 [18]=act_death_18,
};
extern void act_status_2(U);
extern void act_status_4(U);
extern void act_status_end(U);
extern void act_status_3(U);
extern void act_status_5(U);
extern void act_status_6(U);
extern void act_status_7(U);
extern void act_status_8(U);
extern void act_status_0(U);
extern void act_status_9(U);
extern void act_status_10(U);
static Action const status_plan[256]={
 [0]=act_status_0,
 [1]=act_status_0,
 [2]=act_status_2,
 [3]=act_status_3,
 [4]=act_status_4,
 [5]=act_status_5,
 [6]=act_status_6,
 [7]=act_status_7,
 [8]=act_status_8,
 [9]=act_status_9,
 [10]=act_status_10,
};
extern void act_arrival_0(U);
static Action select_action(U g,U n,int fallback){switch(g){
case 0:return idle_plan[n]?idle_plan[n]:(fallback?act_idle_end:0);
case 1:return travel_plan[n]?travel_plan[n]:(fallback?act_travel_end:0);
case 2:return turn_plan[n]?turn_plan[n]:(fallback?act_turn_end:0);
case 3:return air_plan[n]?air_plan[n]:(fallback?act_air_end:0);
case 7:return attack_plan[n]?attack_plan[n]:(fallback?act_attack_end:0);
case 10:return reaction_plan[n]?reaction_plan[n]:(fallback?act_reaction_end:0);
case 11:return death_plan[n]?death_plan[n]:(fallback?act_death_end:0);
case 13:return status_plan[n]?status_plan[n]:(fallback?act_status_end:0);
case 12:return n==0?act_arrival_0:0;
default:return 0;}}
static void bind_fields(ClState*s,U actor){U base=(U)s-actor;
 s->offsets[0]=base+__builtin_offsetof(ClState,family)+0;
 s->offsets[1]=base+__builtin_offsetof(ClState,tail_family)+0;
 s->offsets[2]=base+__builtin_offsetof(ClState,movement)+2;
 s->offsets[3]=base+__builtin_offsetof(ClState,movement)+3;
 s->offsets[4]=base+__builtin_offsetof(ClState,movement)+108;
 s->offsets[5]=base+__builtin_offsetof(ClState,movement)+104;
 s->offsets[6]=base+__builtin_offsetof(ClState,movement)+110;
 s->offsets[7]=base+__builtin_offsetof(ClState,movement)+96;
 s->offsets[8]=base+__builtin_offsetof(ClState,movement)+98;
 s->offsets[9]=base+__builtin_offsetof(ClState,movement)+154;
 s->offsets[10]=base+__builtin_offsetof(ClState,visibility)+0;
 s->offsets[11]=base+__builtin_offsetof(ClState,macro_wait)+0;
 s->offsets[12]=base+__builtin_offsetof(ClState,tuning)+52;
 s->offsets[13]=base+__builtin_offsetof(ClState,movement)+128;
 s->offsets[14]=base+__builtin_offsetof(ClState,movement)+132;
 s->offsets[15]=base+__builtin_offsetof(ClState,movement)+136;
 s->offsets[16]=base+__builtin_offsetof(ClState,movement)+140;
 s->offsets[17]=base+__builtin_offsetof(ClState,movement)+144;
 s->offsets[18]=base+__builtin_offsetof(ClState,movement)+148;
 s->offsets[19]=base+__builtin_offsetof(ClState,movement)+109;
 s->offsets[20]=base+__builtin_offsetof(ClState,movement)+111;
 s->offsets[21]=base+__builtin_offsetof(ClState,visibility)+13;
 s->offsets[22]=base+__builtin_offsetof(ClState,movement)+0;
 s->offsets[23]=base+__builtin_offsetof(ClState,effect)+0;
 s->offsets[24]=base+__builtin_offsetof(ClState,movement)+4;
 s->offsets[25]=base+__builtin_offsetof(ClState,movement)+8;
 s->offsets[26]=base+__builtin_offsetof(ClState,movement)+12;
 s->offsets[27]=base+__builtin_offsetof(ClState,movement)+80;
 s->offsets[28]=base+__builtin_offsetof(ClState,movement)+84;
 s->offsets[29]=base+__builtin_offsetof(ClState,movement)+88;
 s->offsets[30]=base+__builtin_offsetof(ClState,visibility)+12;
 s->offsets[31]=base+__builtin_offsetof(ClState,tuning)+56;
 s->offsets[32]=base+__builtin_offsetof(ClState,movement)+124;
 s->offsets[33]=base+__builtin_offsetof(ClState,movement)+120;
 s->offsets[34]=base+__builtin_offsetof(ClState,movement)+116;
 s->offsets[35]=base+__builtin_offsetof(ClState,movement)+20;
 s->offsets[36]=base+__builtin_offsetof(ClState,movement)+1;
 s->offsets[37]=base+__builtin_offsetof(ClState,tuning)+16;
 s->offsets[38]=base+__builtin_offsetof(ClState,tuning)+20;
 s->offsets[39]=base+__builtin_offsetof(ClState,tuning)+64;
 s->offsets[40]=base+__builtin_offsetof(ClState,tuning)+68;
 s->offsets[41]=base+__builtin_offsetof(ClState,tuning)+60;
 s->offsets[42]=base+__builtin_offsetof(ClState,visibility)+8;
 s->offsets[43]=base+__builtin_offsetof(ClState,movement)+36;
 s->offsets[44]=base+__builtin_offsetof(ClState,movement)+52;
 s->offsets[45]=base+__builtin_offsetof(ClState,tuning)+8;
 s->offsets[46]=base+__builtin_offsetof(ClState,tuning)+12;
 s->offsets[47]=base+__builtin_offsetof(ClState,movement)+152;
 s->offsets[48]=base+__builtin_offsetof(ClState,movement)+64;
}
