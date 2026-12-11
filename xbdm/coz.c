#include "dmincludes.h"

// What each pass over a directory lists. 0 is anything the other passes don't.
static DWORD rgdwPasses[] = { OBJ_TYP_SYMBLINK, OBJ_TYP_DEVICE, 0, OBJ_TYP_DIRECTORY };

static int cDepth = 0; // How many directories deep we are

// Lists a directory of the kernel's object manager, and those inside it
VOID CozListObjects(LPCSTR szDirectory, SOCKET s)
{
	char szIndent[0x20]; // For what is in the directory
	char szDirIndent[0x20]; // For the directory itself
	struct
	{
		ANSI_STRING Name;
		DWORD Type;
		char NameEx[0xF4];
	} odi;
	char szPath[0x100];
	char szTarget[0x100];
	ANSI_STRING as, asLink, asTarget;
	OBJECT_ATTRIBUTES oa;
	NTSTATUS st, stLink;
	HANDLE h, hLink;
	ULONG context, cb;
	BOOL bRestart = FALSE;
	int i;

	ZeroMemory(szIndent, sizeof(szIndent));
	ZeroMemory(szDirIndent, sizeof(szDirIndent));

	if(cDepth == 0)
		strcat_s(szIndent, sizeof(szIndent), "    ");
	else
	{
		for(i = 0;i < cDepth;i++)
			strcat_s(szIndent, sizeof(szIndent), "    ");
		for(i = 0;i < cDepth - 1;i++)
			strcat_s(szDirIndent, sizeof(szDirIndent), "    ");
	}

	RtlInitAnsiString(&as, szDirectory);
	oa.RootDirectory = NULL;
	oa.ObjectName = &as;
	oa.Attributes = OBJ_CASE_INSENSITIVE;

	st = NtOpenDirectoryObject(&h, &oa);
	if(NT_SUCCESS(st))
	{
		FSendLine(s, "%s'%s' (directory)", szDirIndent, szDirectory);

		context = 0;
		i = 0;

		for(;;)
		{
			ZeroMemory(&odi, sizeof(odi));
			st = NtQueryDirectoryObject(h, &odi, sizeof(odi), (BOOLEAN)bRestart, &context, &cb);
			bRestart = FALSE;

			if((DWORD)st == (DWORD)STATUS_NO_MORE_ENTRIES)
			{
				if(i >= 3)
					break;

				i++;
				context = 0;
				bRestart = TRUE;
				continue;
			}

			if(NT_SUCCESS(st))
			{
				if(szDirectory[strlen(szDirectory) - 1] != '\\')
					RtlSnprintf(szPath, sizeof(szPath), "%s\\%s", szDirectory, odi.Name.Buffer);
				else
					RtlSnprintf(szPath, sizeof(szPath), "%s%s", szDirectory, odi.Name.Buffer);

				if(odi.Type == rgdwPasses[i] && rgdwPasses[i] == OBJ_TYP_SYMBLINK)
				{
					FSendLine(s, "%s'%s' ", szIndent, szPath);

					RtlInitAnsiString(&asLink, szPath);
					oa.RootDirectory = NULL;
					oa.ObjectName = &asLink;
					oa.Attributes = OBJ_CASE_INSENSITIVE;

					stLink = NtOpenSymbolicLinkObject(&hLink, &oa);
					if(NT_SUCCESS(stLink))
					{
						asTarget.Buffer = szTarget;
						asTarget.Length = 0;
						asTarget.MaximumLength = sizeof(szTarget);
						ZeroMemory(szTarget, sizeof(szTarget));

						stLink = NtQuerySymbolicLinkObject(hLink, &asTarget, &cb);
						if(NT_SUCCESS(stLink))
							FSendLine(s, "linked to: '%s' (SymbolicLink)", szTarget);
						else
							FSendLine(s, "\r\n    NtQuerySymbolicLinkObject fail = 0x%lX\r\n", stLink);

						NtClose(hLink);
					}
					else
						FSendLine(s, "\r\n    NtOpenSymboliclinkObject fail = 0x%lX\r\n", stLink);
				}
				else if(odi.Type == rgdwPasses[i] && rgdwPasses[i] == OBJ_TYP_DEVICE)
					FSendLine(s, "%s'%s' (Device)", szIndent, szPath);
				else if(odi.Type == rgdwPasses[i] && rgdwPasses[i] == OBJ_TYP_DIRECTORY)
				{
					cDepth++;
					CozListObjects(szPath, s);
					cDepth--;
				}
				else if(rgdwPasses[i] == 0 && odi.Type != OBJ_TYP_DIRECTORY && odi.Type != OBJ_TYP_DEVICE && odi.Type != OBJ_TYP_SYMBLINK)
				{
					if(odi.Type == OBJ_TYP_EVENT)
						FSendLine(s, "%s'%s' (Event)", szIndent, szPath);
					else if(odi.Type == OBJ_TYP_DEBUG)
						FSendLine(s, "%s'%s' (Debug)", szIndent, szPath);
					else
						FSendLine(s, "%s**** '%s' (unknown %08x-'%c%c%c%c')", szIndent, szPath, odi.Type,
							odi.Type & 0xFF, (odi.Type >> 8) & 0xFF, (odi.Type >> 16) & 0xFF, (odi.Type >> 24) & 0xFF);
				}
			}
			else
				FSendLine(s, "NtQueryDirectoryObject = 0x%lX (%s)", st, szDirectory);

			if(FAILED(st))
				break;
		}

		NtClose(h);
	}
	else
		printf("NtOpenDirectoryObject = 0x%lX (%s)\r\n", st, szDirectory);
}
