/* The Editor's shader XML importer (Editor/Inc/UnEdShaderImport.h) uses expat, which the source drop has only
   as an MSVC import library. Where no expat is linked these entry points stand in: no parser is created and
   a parse reports failure. */
#include <stddef.h>

struct XML_ParserStruct;
typedef struct XML_ParserStruct *XML_Parser;
typedef void (*XML_StartElementHandler)(void *userData, const char *name, const char **atts);
typedef void (*XML_EndElementHandler)(void *userData, const char *name);
typedef void (*XML_CharacterDataHandler)(void *userData, const char *s, int len);

XML_Parser XML_ParserCreate(const char *encoding) { (void)encoding; return NULL; }
void XML_ParserFree(XML_Parser parser) { (void)parser; }
void XML_SetElementHandler(XML_Parser parser, XML_StartElementHandler start, XML_EndElementHandler end)
{ (void)parser; (void)start; (void)end; }
void XML_SetCharacterDataHandler(XML_Parser parser, XML_CharacterDataHandler handler) { (void)parser; (void)handler; }
void XML_SetUserData(XML_Parser parser, void *userData) { (void)parser; (void)userData; }
int XML_Parse(XML_Parser parser, const char *s, int len, int isFinal)
{ (void)parser; (void)s; (void)len; (void)isFinal; return 0; }
int XML_GetCurrentLineNumber(XML_Parser parser) { (void)parser; return 0; }
