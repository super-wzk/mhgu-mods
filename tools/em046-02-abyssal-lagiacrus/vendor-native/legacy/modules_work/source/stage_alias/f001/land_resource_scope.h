static uint32_t land_resource_path_arg(uint32_t quest,uint32_t kind,uint32_t id) {
    if(quest==11503u && kind==48u && (id==46u || id==0x022eu)) return 46u|(14u<<8);
    if(quest==11584u && kind==48u && id==13u) return 0x050du;
    return id;
}
