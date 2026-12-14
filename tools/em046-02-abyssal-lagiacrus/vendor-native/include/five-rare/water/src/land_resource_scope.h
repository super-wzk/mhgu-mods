/* The native path decoder 4ECF8 uses variant bits8..11 only for the filename.
 * Change the argument to its path formatter, never the manager's request key,
 * actor species, subtype, AI or ordinary Lagiacrus resource itself. */
static uint32_t land_resource_path_arg(uint32_t quest,uint32_t kind,uint32_t id) {
    return quest==11503 && kind==48 && id==46 ? 46u|(14u<<8) : id;
}
