#ifndef WATER_HH_SONG_RULES_H
#define WATER_HH_SONG_RULES_H
#include "water_hh_song_data.h"
/* JP96 28D6324, including original recipe priority and queue traversal. */
static bool water_hh_recognize(const unsigned char notes[4],unsigned *recipe,unsigned *mask) {
    for(unsigned start=0;start<3;start++)for(unsigned r=0;r<75;r++) {
        unsigned length=0;
        for(unsigned i=0;i<4;i++)length+=water_hh_recipes[r][i]!=0;
        *mask=0;
        if(length>4-start)continue;
        unsigned index=start,pattern=0,position=start;
        while(position<4) {
            unsigned want=water_hh_recipes[r][pattern];
            bool matches=!want || ((want&128)?(want&127)!=notes[index]:(want&127)==notes[index]);
            if(matches) {
                if(want)*mask|=1u<<index;
                pattern++;
                if(pattern+start>=4){*recipe=r;return true;}
            } else if(pattern || !position)break;
            position++;index++;
        }
    }
    return false;
}
/* JP96 28D6484: newest note is queue[0]; attack start owns production. */
static void water_hh_note(unsigned char notes[4],unsigned group,unsigned index) {
    for(unsigned i=3;i>0;i--)notes[i]=notes[i-1];
    notes[0]=water_hh_notes[group][index];
}
#endif
