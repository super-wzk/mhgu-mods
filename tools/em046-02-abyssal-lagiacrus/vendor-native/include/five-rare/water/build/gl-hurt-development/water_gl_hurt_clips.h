/* Accepted common bodies; only GL equipment event1 ->3. */
static unsigned water_gl_hurt_clip(unsigned common) { switch(common) {
case 75:return 95;
case 76:return 96;
case 77:return 97;
case 78:return 98;
case 79:return 99;
case 80:return 100;
case 81:return 101;
case 82:return 102;
case 83:return 103;
case 86:return 104;
case 87:return 105;
case 90:return 106;
case 91:return 107;
case 93:return 108;
default:return common;}}
static unsigned water_gl_hurt_original(unsigned clip) {
static const unsigned original[]={75,76,77,78,79,80,81,82,83,86,87,90,91,93};
return clip>=95 && clip<109?original[clip-95]:clip;}
