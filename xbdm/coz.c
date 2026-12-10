#include "dmincludes.h"

#define INDENT_MAX 8 // Deepest indentation, in levels

static LPCSTR SzIndent(int cLevels)
{
	// Four spaces for each level
	static const char szSpaces[INDENT_MAX * 4 + 1] = "                                ";

	if(cLevels > INDENT_MAX)
		cLevels = INDENT_MAX;

	return szSpaces + (INDENT_MAX - cLevels) * 4;
}

static VOID ListSymbolicLink(LPCSTR szPath, LPCSTR szIndent, SOCKET s)
{
	char szTarget[0x100];
	ANSI_STRING as;
	OBJECT_ATTRIBUTES oa;
	NTSTATUS st;
	HANDLE h;
	ULONG cb;

	FSendLine(s, "%s'%s' ", szIndent, szPath);

	RtlInitAnsiString(&as, szPath);
	oa.Attributes = OBJ_CASE_INSENSITIVE;
	oa.ObjectName = &as;
	oa.RootDirectory = NULL;

	st = NtOpenSymbolicLinkObject(&h, &oa);
	if(FAILED(st))
	{
		FSendLine(s, "\r\n    NtOpenSymboliclinkObject fail = 0x%lX\r\n", st);
		return;
	}

	ZeroMemory(szTarget, sizeof(szTarget));
	as.Buffer = szTarget;
	as.Length = 0;
	as.MaximumLength = sizeof(szTarget);

	st = NtQuerySymbolicLinkObject(h, &as, &cb);
	if(NT_SUCCESS(st))
		FSendLine(s, "linked to: '%s' (SymbolicLink)", szTarget);
	else
		FSendLine(s, "\r\n    NtQuerySymbolicLinkObject fail = 0x%lX\r\n", st);

	NtClose(h);
}

static VOID ListDirectory(LPCSTR szDirectory, SOCKET s, int cDepth)
{
	// What each pass over the directory lists. 0 is anything the other passes don't.
	static const DWORD rgdwPasses[] = { OBJ_TYP_SYMBLINK, OBJ_TYP_DEVICE, 0, OBJ_TYP_DIRECTORY };

	char szPath[0x100];
	OBJECT_DIRECTORY_INFORMATION odi;
	ANSI_STRING as;
	OBJECT_ATTRIBUTES oa;
	NTSTATUS st;
	HANDLE h;
	ULONG context, cb;
	BOOL bRestart;
	LPCSTR szIndent = SzIndent(cDepth ? cDepth : 1);
	int cch = strlen(szDirectory);
	int i;

	RtlInitAnsiString(&as, szDirectory);
	oa.Attributes = OBJ_CASE_INSENSITIVE;
	oa.ObjectName = &as;
	oa.RootDirectory = NULL;

	st = NtOpenDirectoryObject(&h, &oa);
	if(FAILED(st))
	{
		DbgPrint("NtOpenDirectoryObject = 0x%lX (%s)\r\n", st, szDirectory);
		return;
	}

	FSendLine(s, "%s'%s' (directory)", SzIndent(cDepth ? cDepth - 1 : 0), szDirectory);

	for(i = 0;i < sizeof(rgdwPasses) / sizeof(rgdwPasses[0]);i++)
	{
		context = 0;
		bRestart = (i != 0);

		for(;;)
		{
			ZeroMemory(&odi, sizeof(odi));
			st = NtQueryDirectoryObject(h, &odi, sizeof(odi), bRestart, &context, &cb);
			bRestart = FALSE;

			if(st == STATUS_NO_MORE_ENTRIES)
				break;

			if(FAILED(st))
			{
				FSendLine(s, "NtQueryDirectoryObject = 0x%lX (%s)", st, szDirectory);
				NtClose(h);
				return;
			}

			RtlSnprintf(szPath, sizeof(szPath), szDirectory[cch - 1] == '\\' ? "%s%s" : "%s\\%s",
				szDirectory, odi.Name.Buffer);

			switch(odi.Type)
			{
			case OBJ_TYP_SYMBLINK:
				if(rgdwPasses[i] == OBJ_TYP_SYMBLINK)
					ListSymbolicLink(szPath, szIndent, s);
				break;
			case OBJ_TYP_DEVICE:
				if(rgdwPasses[i] == OBJ_TYP_DEVICE)
					FSendLine(s, "%s'%s' (Device)", szIndent, szPath);
				break;
			case OBJ_TYP_DIRECTORY:
				if(rgdwPasses[i] == OBJ_TYP_DIRECTORY)
					ListDirectory(szPath, s, cDepth + 1);
				break;
			default:
				if(rgdwPasses[i])
					break;

				if(odi.Type == OBJ_TYP_EVENT)
					FSendLine(s, "%s'%s' (Event)", szIndent, szPath);
				else if(odi.Type == OBJ_TYP_DEBUG)
					FSendLine(s, "%s'%s' (Debug)", szIndent, szPath);
				else
					FSendLine(s, "%s**** '%s' (unknown %08x-'%c%c%c%c')", szIndent, szPath, odi.Type,
						odi.Type & 0xFF, (odi.Type >> 8) & 0xFF, (odi.Type >> 16) & 0xFF, odi.Type >> 24);
				break;
			}
		}
	}

	NtClose(h);
}

// Lists a directory of the kernel's object manager, and those inside it
VOID CozListObjects(LPCSTR szDirectory, SOCKET s)
{
	ListDirectory(szDirectory, s, 0);
}
