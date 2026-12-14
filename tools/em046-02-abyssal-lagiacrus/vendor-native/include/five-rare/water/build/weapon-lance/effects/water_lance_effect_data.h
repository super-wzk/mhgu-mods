/* Original JP2376720 alpha curves; selectors0/4/6. */
static const unsigned char water_lance_model0_alpha[]={0,63,127,191,255,255,255,255,255,255,255,255,255,255,255,212,170,127,84,42,0};
static const unsigned char water_lance_model4_alpha[]={0,63,127,191,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,229,204,178,153,127,101,76,50,25,0};
static const unsigned char water_lance_model6_alpha[]={0,63,127,191,255,255,235,215,196,176,156,137,117,98,78,58,39,19,0};
typedef struct {unsigned motion,frame,selector,pitch,spin;} WaterLanceModelEvent;
static const WaterLanceModelEvent water_lance_model_events[]={
{1060,10,6,0,16384},
{1061,10,6,0,49152},
{1062,10,6,0,32768},
{1068,20,0,49152,0},
{1069,20,0,16384,0},
{1151,60,4,0,0},
{1167,10,6,0,0},
};
typedef struct {unsigned motion,frame,selector;float scale;} WaterLanceFxEvent;
static const WaterLanceFxEvent water_lance_fx_events[]={
{1151,52,24,1},{1170,56,19,1},{1171,16,21,.7f},{1173,14,18,1.2f},{1174,14,18,1.2f}
};
static const float water_lance_counter_scale[]={0.600000024f,0.616666675f,0.633333385f,0.650000036f,0.666666687f,0.683333337f,0.700000048f,0.716666698f,0.733333349f,0.75f,0.766666651f,0.783333361f,0.800000012f,0.816666663f,0.833333313f,0.850000024f,0.866666675f,0.883333325f,0.899999976f,0.916666687f,0.933333337f,0.949999988f,0.966666698f,0.983333349f,1.0f,0.986111104f,0.972222209f,0.958333313f,0.944444418f,0.930555582f,0.916666687f,0.902777791f,0.888888896f,0.875f,0.861111104f,0.847222209f,0.833333313f,0.819444418f,0.805555582f,0.791666687f,0.777777791f,0.763888896f,0.75f,0.736111104f,0.722222209f,0.708333373f,0.694444418f,0.680555582f,0.666666627f,0.652777791f,0.638888896f,0.625f,0.611111104f,0.597222209f,0.583333373f,0.569444418f,0.555555582f,0.541666627f,0.527777791f,0.513888896f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f};
static const uint32_t water_lance_counter_colour[]={0xff7fffff,0xff7fffff,0xff7afbff,0xff7afbff,0xff76f8ff,0xff76f8ff,0xff72f5ff,0xff72f5ff,0xff6ef2ff,0xff6ef2ff,0xff69efff,0xff69efff,0xff65ecff,0xff65ecff,0xff61e9ff,0xff61e9ff,0xff5de6ff,0xff5de6ff,0xff58e3ff,0xff58e3ff,0xff54e0ff,0xff54e0ff,0xff50ddff,0xff50ddff,0xff4cdaff,0xff4cdaff,0xff47d7ff,0xff47d7ff,0xff43d4ff,0xff43d4ff,0xff3fd1ff,0xff3fd1ff,0xff3bcdff,0xff3bcdff,0xff37caff,0xff37caff,0xff32c7ff,0xff32c7ff,0xff2ec4ff,0xff2ec4ff,0xff2ac1ff,0xff2ac1ff,0xff26beff,0xff26beff,0xff21bbff,0xff21bbff,0xff1db8ff,0xff1db8ff,0xff19b5ff,0xff19b5ff,0xff15b2ff,0xff15b2ff,0xff10afff,0xff10afff,0xff0cacff,0xff0cacff,0xff08a9ff,0xff08a9ff,0xff04a6ff,0xff04a6ff,0xff00a3ff,0xff00a3ff,0xff1fdf0d,0xff1fdf0d,0xff20de0e,0xff20de0e,0xff22dc0f,0xff22dc0f,0xff24da10,0xff24da10,0xff25d910,0xff25d910,0xff27d711,0xff27d711,0xff29d512,0xff29d512,0xff2ad412,0xff2ad412,0xff2cd213,0xff2cd213,0xff2ed014,0xff2ed014,0xff2fcf15,0xff2fcf15,0xff31cd15,0xff31cd15,0xff33cc16,0xff33cc16,0xff34ca17,0xff34ca17,0xff36c818,0xff36c818,0xff37c718,0xff37c718,0xff39c519,0xff39c519,0xff3bc31a,0xff3bc31a,0xff3cc21a,0xff3cc21a,0xff3ec01b,0xff3ec01b,0xff40be1c,0xff40be1c,0xff41bd1d,0xff41bd1d,0xff43bb1d,0xff43bb1d,0xff45b91e,0xff45b91e,0xff46b81f,0xff46b81f,0xff48b620,0xff48b620,0xff4ab420,0xff4ab420,0xff4bb321,0xff4bb321,0xff4db122,0xff4db122,0xff4eb022,0xff4eb022,0xff50ae23,0xff50ae23,0xff52ac24,0xff52ac24,0xff53ab25,0xff53ab25,0xff55a925,0xff55a925,0xff57a726,0xff57a726,0xff58a627,0xff58a627,0xff5aa428,0xff5aa428,0xff5ca228,0xff5ca228,0xff5da129,0xff5da129,0xff5f9f2a,0xff5f9f2a,0xff619d2b,0xff619d2b,0xff629c2b,0xff629c2b,0xff649a2c,0xff649a2c,0xff66992d,0xff66992d,0xff67972d,0xff67972d,0xff69952e,0xff69952e,0xff6a942f,0xff6a942f,0xff6c9230,0xff6c9230,0xff6e9030,0xff6e9030,0xff6f8f31};
static const uint32_t water_lance_finish_colour=0x655bffef;
