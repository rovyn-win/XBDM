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

#ifndef _DMEXPORTS_H
#define _DMEXPORTS_H

// Private exports
PVOID DmAllocatePoolTypeWithTag(ULONG cb, ULONG tag, ULONG type);
HRESULT FGetModuleHandle(LPCSTR ModuleName, PLDR_DATA_TABLE_ENTRY *ppdte, BOOL bSpinLock);
HRESULT HrThreadStopped(DWORD dwThreadId, PDM_THREADSTOP pdmts);

// The 2012 build repeats this code in its callers instead of calling it

// Frees the list that DmWalkLoadedModulesEx or DmWalkModuleSections keeps
static __forceinline HRESULT CloseWalkList(PVOID pdwm)
{
	PLIST_ENTRY ple, pleFree;

	if(!pdwm)
		return E_INVALIDARG;

	ple = ((PLIST_ENTRY)pdwm)->Flink;
	while(ple != (PLIST_ENTRY)pdwm)
	{
		pleFree = ple;

		ple->Flink->Blink = ple->Blink;
		ple->Blink->Flink = ple->Flink;
		ple = ple->Flink;

		ExFreePool(pleFree);
	}

	ExFreePool(pdwm);

	return XBDM_NOERR;
}

static __forceinline HRESULT HrSetSuspended(DWORD dwThreadId, BOOL fSuspend)
{
	PKTHREAD pthr;

	if(FAILED(ObLookupAnyThreadByThreadId(dwThreadId, &pthr)))
		return XBDM_NOTHREAD;

	if(fSuspend)
		KeSuspendThread(pthr);
	else
		KeResumeThread(pthr);
	ObDereferenceObject(pthr);

	return XBDM_NOERR;
}


#endif