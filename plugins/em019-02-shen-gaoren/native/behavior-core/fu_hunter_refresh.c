/* Species55 normal-update refresh entry:09AC5D98..5E00.
 * Source table09BBF024 is null; real09ADA5D8 therefore admits the query.
 * This only decides whether the subsequent virtual+90/preparation/keep path
 * is entered. It is not a complete outer scheduler or a GU action mapping.
 * Fields are FU-normalized. No conversion of signed-byte delay to seconds.
 */
typedef struct {unsigned action298,target_kind4b9;int delay4b4;} FuHunterRefresh;
typedef struct {unsigned query_called,refresh;} FuHunterRefreshOutput;
void shen_hunter_refresh_entry(FuHunterRefresh *s,FuHunterRefreshOutput *out) {
    out->query_called=out->refresh=0;
    unsigned action=(unsigned char)s->action298;
    if(action==5 || action==6 || action==7)return;
    if((unsigned char)s->target_kind4b9==1)s->delay4b4=0;
    if((signed char)s->delay4b4) {
        s->delay4b4=(signed char)((signed char)s->delay4b4-1);return;
    }
    out->query_called=1;out->refresh=1;
}
