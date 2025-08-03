#include "riivolution_config.h"
#include "launcher.h"

using std::string;
using std::vector;
using std::map;

#include <sys/param.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <malloc.h>
#include <FileOperations/DirList.h>
#include <FileOperations/File.hpp>
#include <FileOperations/fileops.h>
#include <sys/stat.h>
#include <usbloader/disc.h>

#include "xml/pugixml.hpp"

#define RIIVOLUTION_CONFIG_PATH (RIIVOLUTION_PATH "/config")

#define ELEMENT_ATTRIBUTE(str, condition) attribute = UTF8ToLatin1(reader.get_attribute(str)); if (!attribute.empty() && (condition))
#define ELEMENT_LOOP if (!reader.is_empty_element()) while (reader.read())
#define ELEMENT_VALUE() UTF8ToLatin1(reader.get_value())
#define ELEMENT_BOOL() !strcasecmp(attribute.c_str(), "yes") || !strcasecmp(attribute.c_str(), "true")
static s64 ELEMENT_INT(string str)
{
	if (str.compare(0, 2, "0x"))
		return strtoll(str.c_str(), NULL, 10);
	else
		return strtoll(str.c_str() + 2, NULL, 16);
}

static void HexToBytes(void* mem, const char* source)
{
	u8* dest = (u8*)mem;
	bool mod = true;
	while (*source) {
    	u8 chr = tolower(*source);
    	chr = chr - ((chr > '9') ? ('a' - 10) : '0');
    	if (mod)
    		*dest = chr << 4;
    	else {
    		*dest = *dest | (chr & 0x0F);
    		dest++;
    	}
    	mod = !mod;
    	source++;
    }
}

static string UTF8ToLatin1(string str)
{
	// Bleh, maybe we should only bother running this when the encoding has been specified as latin-1
	bool utf8 = false;
	for (u32 i = 0; i < str.size(); i++) {
		if (str[i] & 0x80) {
			utf8 = true;
			break;
		}
	}
	if (!utf8)
		return str;

	string ret;
	for (u32 i = 0; i < str.size(); i++) {
		if (str[i] & 0x80) {
			ret += ((str[i] & 0x1F) << 6) + (str[i + 1] & 0x3f);
			i++;
		} else
			ret += str[i];
	}
	return ret;
}

string PathCombine(string path, string file)
{
	if (path.empty())
		return file;
	if (file.empty())
		return path;

	bool flag = true;
	while (flag) {
		flag = false;
		if (!strncmp(file.c_str(), "../", 3)) {
			string::size_type pos = path.find_last_of('/', path.size() - 1);
			if (pos != string::npos)
				path = path.substr(0, pos);

			file = file.substr(3);

			flag = true;
		} else if (!strncmp(file.c_str(), "./", 2)) {
			file = file.substr(2);

			flag = true;
		}
	}

	if (path[path.size() - 1] == '/' && file[0] == '/')
		return path + file.substr(1);

	if (path[path.size() - 1] == '/' || file[0] == '/')
		return path + file;

	return path + "/" + file;
}

// If 'file' starts with '/', it is treated as an absolute path
static string AbsolutePathCombine(string path, string file, string rootfs)
{
	if (file.empty())
		return path;

	if (file[0] == '/')
		return PathCombine(rootfs, file);

	return PathCombine(path, file);
}

#define TEST_ATTRIBUTE(root_node, str, condition) attribute = std::string(root_node.attribute(attribute).value()); if (!strcmp(str, "") && (condition))

// Round down for "extra content at end of document" by finding the last '>'
#define TRIM_XML() \
	while (length > 1 && xmldata[length - 1] != '>') \
		length--; \
	if (length == 0) \
		return false; // Not an xml document


bool ParseXMLs(vector<RiiDisc>* discs, struct discHdr* gameHdr)
{
	
	ParseXMLs(RIIVOLUTION_PATH, "/", discs, gameHdr);

	return true;
}

#define GET_PARAM(param_node, params) \
	{ \
		string key; \
		string value; \
		TEST_ATTRIBUTE(param_node, "name", true) \
			key = attribute; \
		TEST_ATTRIBUTE(param_node, "value", true) \
			value = attribute; \
		(params)[key] = value; \
	}

#define DEFINE_PARAMS(root_node, params) \
	for (pugi::xml_node param_node: root_node.children("param")) { \
		GET_PARAM(param_node, params); \
	}

bool ParseXML(const char* xmldata, int length, vector<RiiDisc>* discs, const char* rootpath, const char* rootfs, struct discHdr* gameHdr)
{
	TRIM_XML();

	RiiDisc disc;

	string xmlroot = rootpath;
	pugi::xml_document xmlDoc;


	pugi::xml_parse_result result = xmlDoc.load_string(xmldata);

	if (!result) {
		return false;
	}
	string attribute;

	pugi::xml_node disc_node = xmlDoc.child("wiidisc");

	if (disc_node.attribute("version").as_int() != 1)  {
		return false;
	}

	int shiftfiles = -1;

	TEST_ATTRIBUTE(disc_node, "root", true)
		xmlroot = AbsolutePathCombine(xmlroot, attribute, rootfs);

	TEST_ATTRIBUTE(disc_node, "shiftfiles", true)
		shiftfiles = ELEMENT_BOOL() ? 1 : 0;


	pugi::xml_node id_node = disc_node.child("id");
	TEST_ATTRIBUTE(id_node, "game", memcmp(gameHdr->id, attribute.c_str(), attribute.length())) {
		return false;
	}
	TEST_ATTRIBUTE(id_node, "developer", memcmp(gameHdr->id + 4, attribute.c_str(), attribute.length())) {
		return false;
	}
	TEST_ATTRIBUTE(id_node, "disc",  (u8)ELEMENT_INT(attribute) != gameHdr->disc_no) {
		return false;
	}
	TEST_ATTRIBUTE(id_node, "version", (u8)ELEMENT_INT(attribute) != gameHdr->disc_ver) {
		return false;
	}

	{
		pugi::xml_node region_node = id_node.child("region");
		if (region_node != nullptr) {
			TEST_ATTRIBUTE(region_node, "type", attribute[0] != gameHdr->id[3]) {
				return false;
			}
		}
	
	}

	//TODO: NETWORK
	

	pugi::xml_node options_node = disc_node.child("options");

	if (options_node != nullptr) {
		for (pugi::xml_node child: options_node.children()) {
			string da_name = child.name();
			if (!da_name.compare("macro")) {
				RiiMacro macro;
				TEST_ATTRIBUTE(child, "name", true)
					macro.Name = attribute;
				TEST_ATTRIBUTE(child, "id", true)
					macro.ID = attribute;

				DEFINE_PARAMS(child, macro.Params);

				disc.Macros.push_back(macro);
			} else if (!da_name.compare("section")) {
				RiiSection section;
				
				TEST_ATTRIBUTE(child, "name", true)
					section.Name = attribute;
				TEST_ATTRIBUTE(child, "id", true)
					section.ID = attribute;
				// LOL
				else
					section.ID = section.Name;

				for (pugi::xml_node option_node: child.children("option")) {
					RiiOption option;
					option.Default = 0;
					
					TEST_ATTRIBUTE(option_node, "name", true)
						option.Name = attribute;
					TEST_ATTRIBUTE(option_node, "id", true)
						option.ID = attribute;
					else
						option.ID = section.ID + option.Name;

					TEST_ATTRIBUTE(option_node, "default", true)
						option.Default = ELEMENT_INT(attribute);

					DEFINE_PARAMS(option_node, option.Params);
					for (pugi::xml_node choice_node: option_node.children("choice")) {
						RiiChoice choice;
						// ???
						// choice.Filesystem = fs;
						TEST_ATTRIBUTE(choice_node, "name", true)
							choice.Name = attribute;
						TEST_ATTRIBUTE(choice_node, "id", true)
							choice.ID = rootpath + attribute;
						else
							choice.ID = rootpath + option.ID + choice.Name;

						DEFINE_PARAMS(choice_node, choice.Params);

						for (pugi::xml_node patch_node: choice_node.children("patch")) {
							RiiChoice::Patch patch;
							TEST_ATTRIBUTE(choice_node, "id", true)
								patch.ID = rootpath + attribute;

							// EVERYONE HAS A PARAM!!!!!!!!!!!!!!
							DEFINE_PARAMS(patch_node, patch.Params);

							choice.Patches.push_back(patch);
						}

						option.Choices.push_back(choice);
					}
					section.Options.push_back(option);

				}
				disc.Sections.push_back(section);
			}
		}
	}

	
	for (pugi::xml_node patch_node: disc_node.children("patch")) {
		RiiPatch patch;
		string id;
		string patchroot = xmlroot;

		TEST_ATTRIBUTE(patch_node, "id", true)
			id = rootpath + attribute;
		TEST_ATTRIBUTE(patch_node, "root", true)
			patchroot = AbsolutePathCombine(xmlroot, attribute, rootfs);


		for (pugi::xml_node file_patch_node: patch_node.children("file")) {
			RiiFilePatch file;
			TEST_ATTRIBUTE(file_patch_node, "resize", true)
				file.Resize = ELEMENT_BOOL();
			TEST_ATTRIBUTE(file_patch_node, "create", true)
				file.Create = ELEMENT_BOOL();
			TEST_ATTRIBUTE(file_patch_node, "disc", true)
				file.Disc = attribute;
			TEST_ATTRIBUTE(file_patch_node, "offset", true)
				file.Offset = ELEMENT_INT(attribute);
			TEST_ATTRIBUTE(file_patch_node, "external", true)
				file.External = AbsolutePathCombine(patchroot, attribute, rootfs);
			TEST_ATTRIBUTE(file_patch_node, "fileoffset", true)
				file.FileOffset = ELEMENT_INT(attribute);
			TEST_ATTRIBUTE(file_patch_node, "length", true)
				file.Length = ELEMENT_INT(attribute);

			patch.Files.push_back(file);
		}

		for (pugi::xml_node folder_node: patch_node.children("folder")) {
			RiiFolderPatch folder;
			TEST_ATTRIBUTE(folder_node, "create", true)
				folder.Create = ELEMENT_BOOL();
			TEST_ATTRIBUTE(folder_node, "resize", true)
				folder.Resize = ELEMENT_BOOL();
			TEST_ATTRIBUTE(folder_node, "recursive", true)
				folder.Recursive = ELEMENT_BOOL();
			TEST_ATTRIBUTE(folder_node, "length", true)
				folder.Length = ELEMENT_INT(attribute);
			TEST_ATTRIBUTE(folder_node, "disc", true)
				folder.Disc = attribute;
			TEST_ATTRIBUTE(folder_node, "external", true)
				folder.External = AbsolutePathCombine(patchroot, attribute, rootfs);
			patch.Folders.push_back(folder);
		}

		for (pugi::xml_node shift_node: patch_node.children("shift")) {
			RiiShiftPatch shift;
			TEST_ATTRIBUTE(shift_node, "source", true)
				shift.Source = attribute;
			TEST_ATTRIBUTE(shift_node, "destination", true)
				shift.Destination = attribute;

			patch.Shifts.push_back(shift);
		}


		{
			pugi::xml_node savegame_node = patch_node.child("savegame");
			if (savegame_node != nullptr) {
				RiiSavegamePatch savegame;
				TEST_ATTRIBUTE(savegame_node, "external", true)
					savegame.External = AbsolutePathCombine(patchroot, attribute, rootfs);
				TEST_ATTRIBUTE(savegame_node, "clone", true)
					savegame.Clone = ELEMENT_BOOL();
	
				patch.Savegame = savegame;
			}
		}

		{
			pugi::xml_node dlc_node = patch_node.child("dlc");
			if (dlc_node != nullptr) {
				RiiDLCPatch dlc;
				TEST_ATTRIBUTE(dlc_node, "external", true)
					dlc.External = AbsolutePathCombine(patchroot, attribute, rootfs);

				patch.DLC = dlc;
			}
		}


		for (pugi::xml_node memory_node: patch_node.children("memory")) {
			RiiMemoryPatch memory;
			TEST_ATTRIBUTE(memory_node, "offset", true)
				memory.Offset = ELEMENT_INT(attribute);
			TEST_ATTRIBUTE(memory_node, "search", true)
				memory.Search = ELEMENT_BOOL();
			TEST_ATTRIBUTE(memory_node, "ocarina", true)
				memory.Ocarina = ELEMENT_BOOL();
			TEST_ATTRIBUTE(memory_node, "align", true)
				memory.Align = ELEMENT_INT(attribute);
			TEST_ATTRIBUTE(memory_node, "valuefile", true)
				memory.ValueFile = AbsolutePathCombine(patchroot, attribute, rootfs);
			TEST_ATTRIBUTE(memory_node, "value", true) {
				if (!attribute.compare(0, 2, "0x"))
					attribute = attribute.substr(2);
				int length = attribute.size() / 2;
				memory.Value = new u8[length];
				if (memory.Value) {
					HexToBytes(memory.Value, attribute.c_str());
					memory.Length = length;
				}
			}
			TEST_ATTRIBUTE(memory_node, "original", true) {
				if (!attribute.compare(0, 2, "0x"))
					attribute = attribute.substr(0, 2);
				int length = attribute.size() / 2;
				memory.Original = new u8[length];
				if (memory.Original) {
					HexToBytes(memory.Original, attribute.c_str());
					if (!memory.Length)
						memory.Length = length;
				}
			} 

			patch.Memory.push_back(memory);
		}



		disc.Patches[id] = patch;
	}


	if (shiftfiles >= 0)
		RVL_SetAlwaysShift(shiftfiles);
	discs->push_back(disc);

	return true;
}

#define STD_APPEND(list, toadd) \
		(list).insert((list).end(), (toadd).begin(), (toadd).end())
#define STD_APPEND_MAP(list, toadd) \
		(list).insert((toadd).begin(), (toadd).end())

static RiiSection* CreateSectionByID(RiiDisc* disc, RiiSection* section)
{
	for (vector<RiiSection>::iterator iter = disc->Sections.begin(); iter != disc->Sections.end(); iter++) {
		if (!iter->ID.compare(section->ID))
			return &*iter;
	}

	RiiSection newsection;
	newsection.ID = section->ID;
	newsection.Name = section->Name;
	disc->Sections.push_back(newsection);
	return &*disc->Sections.rbegin();
}

static RiiOption* GetOptionByID(RiiSection* section, string id)
{
	for (vector<RiiOption>::iterator option = section->Options.begin(); option != section->Options.end(); option++) {
		if (id == option->ID)
			return &*option;
	}
	return NULL;
}

static void AddOption(RiiSection* section, RiiOption* option)
{
	RiiOption* found = GetOptionByID(section, option->ID);
	if (found)
		STD_APPEND(found->Choices, option->Choices);
	else
		section->Options.push_back(*option);
}

RiiDisc CombineDiscs(vector<RiiDisc>* discs)
{
	RiiDisc ret;

	for (vector<RiiDisc>::iterator disc = discs->begin(); disc != discs->end(); disc++) {
		for (vector<RiiSection>::iterator section = disc->Sections.begin(); section != disc->Sections.end(); section++) {
			RiiSection* retsection = CreateSectionByID(&ret, &*section);
			for (vector<RiiOption>::iterator option = section->Options.begin(); option != section->Options.end(); option++) {
				bool macroed = false;
				for (vector<RiiMacro>::iterator macro = disc->Macros.begin(); macro != disc->Macros.end(); macro++) {
					if (!option->ID.compare(macro->ID)) {
						macroed = true;
						RiiOption newoption = *option;
						newoption.Name = macro->Name;
						newoption.ID += macro->Name;
						STD_APPEND_MAP(newoption.Params, macro->Params);
						AddOption(retsection, &newoption);
					}
				}
				if (!macroed)
					AddOption(retsection, &*option);
			}
		}

		STD_APPEND_MAP(ret.Patches, disc->Patches);

		// TODO: Expand folder patches into files now?
	}

	return ret;
}

void ParseXMLs(const char* rootpath, const char* rootfs, vector<RiiDisc>* discs, struct discHdr* gameHdr)
{

	DirList dirList(rootpath, "xml", DirList::Files | DirList::CheckSubfolders);

	for (int i = 0; i < dirList.GetFilecount(); i++) {
		const char* filename = dirList.GetFilepath(i);

		CFile file;

		if (file.open(filename, "r") < 0)
			continue;
		char* xmldata = (char*)memalign(0x20, ROUND_UP(file.size(), 0x20));
		if (!xmldata)
			continue;
		int read_res = file.read((u8*)xmldata, file.size());
		ParseXML(xmldata, read_res, discs, rootpath, rootfs, gameHdr);
		free(xmldata);
	}
}

struct RiiConfig { string ID; int Default; };
bool ParseConfigXML(const char* xmldata, int length, RiiDisc* disc)
{
	TRIM_XML();

	vector<RiiConfig> config;



	pugi::xml_document xmlDoc;

	pugi::xml_parse_result result = xmlDoc.load_string(xmldata);

	if (!result)
		return false;

	string attribute;

	pugi::xml_node root_node = xmlDoc.child("riivolution");

	if (!root_node || root_node.attribute("version").as_int() != 2)
		return false;


	for (pugi::xml_node option_node: root_node.children("option")) {
		RiiConfig conf;
		TEST_ATTRIBUTE(option_node, "id", true)
			conf.ID = attribute;
		TEST_ATTRIBUTE(option_node, "default", true)
			conf.Default = ELEMENT_INT(attribute);

		config.push_back(conf);
	}


	for (vector<RiiSection>::iterator section = disc->Sections.begin(); section < disc->Sections.end(); section++) {
		for (vector<RiiOption>::iterator option = section->Options.begin(); option != section->Options.end(); option++) {
			for (vector<RiiConfig>::iterator choice = config.begin(); choice != config.end(); choice++) {
				if (option->ID == choice->ID) {
					if ((u32)choice->Default <= option->Choices.size())
						option->Default = choice->Default;
					break;
				}
			}
		}
	}

	return true;
}

void ParseConfigXMLs(RiiDisc* disc, struct discHdr* gameHdr)
{
	char filename[MAXPATHLEN];
	strcpy(filename, RIIVOLUTION_CONFIG_PATH);
	strcat(filename, "/");
	strncat(filename, (const char*)gameHdr->id, 4);
	strcat(filename, ".xml");

	struct stat st;
	if (stat(filename, &st))
		return;
	FILE* fd = fopen(filename, "r");
	if (!fd)
		return;
	char* xmldata = (char*)memalign(0x20, ROUND_UP(st.st_size, 0x20));
	if (!xmldata)
		return;
	int read = fread(xmldata, sizeof(char), st.st_size, fd);
	fclose(fd);
	ParseConfigXML(xmldata, read, disc);
	free(xmldata);
}

struct xml_string_writer: pugi::xml_writer
{
    std::string result;

    virtual void write(const void* data, size_t size)
    {
        result.append(static_cast<const char*>(data), size);
    }
};

void SaveConfigXML(RiiDisc* disc, struct discHdr* gameHdr)
{
	char filename[MAXPATHLEN];
	strcpy(filename, RIIVOLUTION_CONFIG_PATH);
	strcat(filename, "/");
	strncat(filename, (const char*)gameHdr->id, 4);
	strcat(filename, ".xml");


	if (!CreateSubfolder(RIIVOLUTION_CONFIG_PATH))
		return;



	FILE* fd = fopen(filename, "w");
	if (!fd)
		return;


	pugi::xml_document doc;

	pugi::xml_node root_node = doc.append_child("riivolution");

	root_node.append_attribute("version") = "2";

	char choice[0x10];

	for (vector<RiiSection>::iterator section = disc->Sections.begin(); section != disc->Sections.end(); section++) {
		for (vector<RiiOption>::iterator option = section->Options.begin(); option != section->Options.end(); option++) {

			pugi::xml_node node = root_node.append_child("option");
			node.append_attribute("id") = option->ID; // TODO: Save section as well
			sprintf(choice, "%d", option->Default);
			node.append_attribute("default") = choice;
		}
	}



	xml_string_writer writer;

	doc.save(writer);

	string xml = writer.result;

	fwrite(xml.c_str(), sizeof(char), xml.size(), fd);

	fclose(fd);
}

u8* RiiMemoryPatch::GetValue(std::string path)
{
	u8* value = Value;
	struct stat st;
	if (!value && path.size() && stat(path.c_str(), &st)) {
		FILE* fd = fopen(path.c_str(), "r");
		if (fd) {
			value = (u8*)memalign(0x20, ROUND_UP(st.st_size, 0x20));
			if (value) {
				int read = fread(value, sizeof(char), st.st_size, fd);
				Length = read;
			}
			fclose(fd);
		}
	}

	return value;
}
