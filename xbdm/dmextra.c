/*
 Copyright (c) 2013 Nathan LeRoux
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 */

#define NOD3D // Its inline functions would add their tables
#include "dmincludes.h"

// The exports that the 2012 build doesn't have, and the commands of plugins.
// This section comes after all other code, so that the rest of XBDM keeps the
// addresses of the 2012 build.
#pragma code_seg(".dmextra")
#pragma data_seg(".zdata")
#pragma comment(linker, "/merge:.zdata=.data")

// These are for the library. Naming them here gives them the order, and with it
// the addresses, that they have in the 2012 build.
#pragma comment(linker, "/include:RtlUnicodeToMultiByteN")
#pragma comment(linker, "/include:MmAllocatePhysicalMemoryEx")
#pragma comment(linker, "/include:MmFreePhysicalMemory")
#pragma comment(linker, "/include:MmQueryAddressProtect")
#pragma comment(linker, "/include:NtWaitForSingleObjectEx")
#pragma comment(linker, "/include:NtOpenFile")
#pragma comment(linker, "/include:KeDelayExecutionThread")

// A command that a plugin registered through ordinal 30 or 72. These stay in
// the list for good, because the server thread walks it without a lock.
typedef struct _DMPLUGIN
{
	struct _DMPLUGIN *pNext;
	PDM_CMDPROC pdmcp; // NULL if the plugin removed the command
	char szName[64];
} DMPLUGIN, *PDMPLUGIN;

PDMPLUGIN pdmpFirst = NULL;

static PDMPLUGIN FindPlugin(LPCSTR szName)
{
	PDMPLUGIN pdmp;

	for(pdmp = pdmpFirst;pdmp && stricmp(pdmp->szName, szName);pdmp = pdmp->pNext);

	return pdmp;
}

DMHRAPI DmRegisterCommandProcessorEx(LPCSTR szProcessor, PDM_CMDPROC pfn, BOOL fThread)
{
	PDMPLUGIN pdmp;

	if(!szProcessor || !szProcessor[0] || strlen(szProcessor) >= sizeof(pdmp->szName))
		return E_INVALIDARG;

	pdmp = FindPlugin(szProcessor);

	if(pdmp)
		pdmp->pdmcp = pfn;
	else if(pfn)
	{
		pdmp = (PDMPLUGIN)DmAllocatePool(sizeof(DMPLUGIN));
		if(!pdmp)
			return E_OUTOFMEMORY;

		strcpy(pdmp->szName, szProcessor);
		pdmp->pdmcp = pfn;
		pdmp->pNext = pdmpFirst;
		__lwsync();
		pdmpFirst = pdmp;
	}

	return XBDM_NOERR;
}

DMHRAPI DmRegisterCommandProcessor(LPCSTR szProcessor, PDM_CMDPROC pfn)
{
	return DmRegisterCommandProcessorEx(szProcessor, pfn, FALSE);
}

// The name of the command at *pi for the help command, NULL after the last one
__declspec(noinline) LPCSTR SzNextCommand(DWORD *pi)
{
	PDMPLUGIN pdmp;
	DWORD i;

	while(*pi < DM_BUILTIN_COMMANDS)
	{
		i = (*pi)++;

		if(rgbcmd[i].szName[0] != ' ') // Not one of the removed commands
			return rgbcmd[i].szName;
	}

	i = (*pi)++ - DM_BUILTIN_COMMANDS;

	for(pdmp = pdmpFirst;pdmp;pdmp = pdmp->pNext)
		if(pdmp->pdmcp && i-- == 0)
			return pdmp->szName;

	return NULL;
}

// Runs a command that isn't built in. sz holds its name, cch is the line's length.
__declspec(noinline) VOID DoPluginCommand(PDMCONN pdmc, DWORD cch, LPSTR sz, LPSTR szResp, DWORD cchResp,
	LPSTR szUnknown)
{
	PDMPLUGIN pdmp = FindPlugin(sz);
	PDM_CMDPROC pdmcp = pdmp ? pdmp->pdmcp : NULL;
	HRESULT hr;

	memcpy(sz, pdmc->szRecv, cch);
	sz[cch] = 0;
	if(cch && sz[cch - 1] == '\r')
		sz[cch - 1] = 0;

	if(!pdmcp)
	{
		DbgPrint(szUnknown, sz);
		SendHrSzResp(pdmc->s, XBDM_INVALIDCMD, SzStdResponse(XBDM_INVALIDCMD), sz);
		return;
	}

	szResp[0] = 0;

	pdmc->dmcc.HandlingFunction = NULL;
	pdmc->dmcc.DataSize = -1;
	pdmc->dmcc.Buffer = NULL;
	pdmc->dmcc.BufferSize = 0;
	pdmc->dmcc.CustomData = &pdmc->dmcd;
	pdmc->dmcc.BytesRemaining = 0;

	pdmc->hr = hr = pdmcp(sz, szResp, cchResp, &pdmc->dmcc);

	if(hr == XBDM_MULTIRESPONSE
		|| hr == XBDM_BINRESPONSE
		|| hr == XBDM_READYFORBIN)
		pdmc->bConversation = TRUE;

	if(!pdmc->bKeepAlive && SendHrSzResp(pdmc->s, hr, szResp[0] ? szResp : SzStdResponse(hr), sz) <= 0)
		pdmc->bShutdown = TRUE;
}

DMHRAPI DmGetProcAddress(HMODULE moduleHandle, DWORD ordinal, PVOID pAddress)
{
	NTSTATUS status;
	if(!moduleHandle || !ordinal || !pAddress)
		return E_INVALIDARG;
	status = XexGetProcedureAddress(moduleHandle, ordinal, pAddress);
	return NT_SUCCESS(status) ? XBDM_NOERR : XBDM_NOSUCHFILE;
}

XBDMAPI BOOL DmIsDebuggerPresent(void)
{
	return g_dmGlobals.bDebugging;
}

DMHRAPI DmSendNotificationString(LPCSTR sz)
{
	if(!sz) return E_INVALIDARG;
	DbgPrint("%s", sz);
	return XBDM_NOERR;
}

DMHRAPI DmReboot(DWORD dwFlags)
{
	return DmRebootEx(dwFlags, NULL, NULL, NULL);
}

DMHRAPI DmSetDumpMode(DWORD dwDumpMode)
{
	if(dwDumpMode > DM_DUMPMODE_DISABLED)
		return E_INVALIDARG;

	g_dmGlobals.dwDumpMode = dwDumpMode;
	g_dmGlobals.bDirty = TRUE;
	
	return XBDM_NOERR;
}

DMHRAPI DmGetDumpMode(DWORD * pdwDumpMode)
{
	if(!pdwDumpMode)
		return E_INVALIDARG;

	*pdwDumpMode = g_dmGlobals.dwDumpMode;

	return XBDM_NOERR;
}

VOID __stdcall DmFreePool(PVOID p)
{
	ExFreePool(p);
}

DMHRAPI DmGetMemory(LPCVOID lpbAddr, DWORD cb, LPVOID lpbBuf,
    LPDWORD pcbRet)
{
	DWORD page;
	DWORD addr;
	LPCSTR lpBuf = (LPCSTR)lpbBuf;
	LPSTR lpAddr = (LPSTR)lpbAddr;
	BOOL pageValid = TRUE;

	if(!lpbBuf)
		return E_INVALIDARG;

	addr = (DWORD)lpbAddr;
	page = addr + 0x1000;

	while(pageValid && (addr < (DWORD)lpbAddr + cb))
	{
		if((addr ^ page) & 0xFFFFF000)
		{
			page = addr & 0xFFFFF000;
			pageValid = MmIsAddressValid((LPVOID)addr);
		}

		if(pageValid)
			pageValid = FGetMemory(addr, (PBYTE)lpBuf);

		lpBuf++;
		addr++;
	}

	if(!pageValid)
		return XBDM_MEMUNMAPPED;

	return XBDM_NOERR;
}

DMHRAPI DmSetMemory(LPVOID lpbAddr, DWORD cb, LPCVOID lpbBuf,
    LPDWORD pcbRet)
{
	DWORD page;
	DWORD addr;
	LPCSTR lpBuf = (LPCSTR)lpbBuf;
	LPSTR lpAddr = (LPSTR)lpbAddr;
	BOOL pageValid = TRUE;

	if(!lpbBuf)
		return E_INVALIDARG;

	addr = (DWORD)lpbAddr;
	page = addr + 0x1000;

	while(pageValid && (addr < (DWORD)lpbAddr + cb))
	{
		if((addr ^ page) & 0xFFFFF000)
		{
			page = addr & 0xFFFFF000;
			pageValid = MmIsAddressValid((LPVOID)addr);
		}

		if(pageValid)
			pageValid = FSetMemory(addr, *lpBuf);

		lpBuf++;
		addr++;
	}

	if(!pageValid)
		return XBDM_MEMUNMAPPED;

	return XBDM_NOERR;
}

DMHRAPI DmWalkLoadedModules(PDM_WALK_MODULES *ppdwm, PDMN_MODLOAD pdml)
{
	HRESULT hr;
	DMN_MODLOAD_EX dml;

	dml.SizeOfStruct = sizeof(DMN_MODLOAD_EX);

	hr = DmWalkLoadedModulesEx(ppdwm, &dml);

	if(pdml)
		memcpy(pdml, dml.Name, sizeof(DMN_MODLOAD));

	return hr;
}

DMHRAPI DmCloseLoadedModules(PDM_WALK_MODULES pdwm)
{
	return CloseWalkList(pdwm);
}

DMHRAPI DmCloseModuleSections(PDM_WALK_MODSECT pWalkMod)
{
	return CloseWalkList(pWalkMod);
}

DMHRAPI DmIsThreadStopped(DWORD dwThreadId, PDM_THREADSTOP pdmts)
{
	DM_THREADSTOP dmts;
	HRESULT hr;

	ZeroMemory(&dmts, sizeof(dmts));
	hr = HrThreadStopped(dwThreadId, &dmts);
	*pdmts = dmts;

	return hr;
}

DMHRAPI DmStopOn(DWORD dwStopFlags, BOOL fStop)
{
	// We should probably be synchronizing this for when titles feel like being dicks and not synchronizing
	// Oh well :/

	if(fStop)
		g_dmGlobals.dwStopFlags |= dwStopFlags;
	else
		g_dmGlobals.dwStopFlags &= ~dwStopFlags;

	return XBDM_NOERR;
}

DMHRAPI DmSuspendThread(DWORD dwThreadId)
{
	return HrSetSuspended(dwThreadId, TRUE);
}

DMHRAPI DmResumeThread(DWORD dwThreadId)
{
	return HrSetSuspended(dwThreadId, FALSE);
}
