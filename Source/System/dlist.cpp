// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
*/
/*---------------------------------------------------------------------------
 * Doubly-linked intrusive list — C++ translation.
 *
 * Design:
 *   TDLITEM is an intrusive node: embedded as the FIRST member of every
 *   container struct.  This preserves pointer equality between a TDLITEM*
 *   and the containing object pointer, enabling O(1) casts throughout
 *   the GUI and event subsystems.
 *
 *   All public functions are interrupt-safe (disable/restore pattern).
 *   All void* → typed-pointer conversions use static_cast<> (C++ safe).
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "memory.h"
#include "dlist.h"

/* ---- private helpers ----------------------------------------------------- */

static pDLITEM DL_ItemByData(pDLIST DList, void *Data, int32_t *Index)
{
    pDLITEM tmpItem = nullptr;
    int32_t Result  = -1;

    if ((DList != nullptr) && (Data != nullptr))
    {
        tmpItem = DList->First;
        if (Index == nullptr)
        {
            while (tmpItem != nullptr)
            {
                if (tmpItem->Data == Data) break;
                tmpItem = tmpItem->Next;
            }
        }
        else
        {
            int32_t i;
            for (i = 0; tmpItem != nullptr; i++)
            {
                if (tmpItem->Data == Data) { Result = i; break; }
                tmpItem = tmpItem->Next;
            }
        }
    }
    if (Index != nullptr) *Index = Result;
    return tmpItem;
}

static pDLITEM DL_ItemByDataRev(pDLIST DList, void *Data, int32_t *Index)
{
    pDLITEM tmpItem = nullptr;
    int32_t Result  = -1;

    if ((DList != nullptr) && (Data != nullptr))
    {
        tmpItem = DList->Last;
        if (Index == nullptr)
        {
            while (tmpItem != nullptr)
            {
                if (tmpItem->Data == Data) break;
                tmpItem = tmpItem->Prev;
            }
        }
        else
        {
            int32_t i;
            for (i = static_cast<int32_t>(DList->Count) - 1; tmpItem != nullptr; i--)
            {
                if (tmpItem->Data == Data) { Result = i; break; }
                tmpItem = tmpItem->Prev;
            }
        }
    }
    if (Index != nullptr) *Index = Result;
    return tmpItem;
}

static int32_t DL_IndexOfItem(pDLIST DList, pDLITEM Item)
{
    int32_t i, Result = -1;

    if ((DList != nullptr) && (Item != nullptr))
    {
        pDLITEM tmpItem = DList->First;
        for (i = 0; tmpItem != nullptr; i++)
        {
            if (tmpItem == Item) { Result = i; break; }
            tmpItem = tmpItem->Next;
        }
    }
    return Result;
}

static pDLITEM DL_ItemByIndex(pDLIST DList, uint32_t Index)
{
    pDLITEM tmpItem = nullptr;

    if ((DList != nullptr) && (Index < DList->Count))
    {
        if (Index < DList->Count / 2)
        {
            tmpItem = DList->First;
            for (uint32_t i = 0; i < Index; i++)
            {
                if (tmpItem != nullptr) tmpItem = tmpItem->Next;
                else return nullptr;
            }
        }
        else
        {
            tmpItem = DList->Last;
            for (uint32_t i = DList->Count - 1; i > Index; i--)
            {
                if (tmpItem != nullptr) tmpItem = tmpItem->Prev;
                else return nullptr;
            }
        }
    }
    return tmpItem;
}

/* ---- public API ---------------------------------------------------------- */

pDLIST DL_Create(void)
{
    pDLIST tmpDList = static_cast<pDLIST>(malloc(sizeof(TDLIST)));
    if (tmpDList != nullptr) memset(tmpDList, 0x00, sizeof(TDLIST));
    return tmpDList;
}

pDLIST DL_Delete(pDLIST DList, boolean FreeData)
{
    if (DList != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        pDLITEM  tmpItem  = DList->First;

        if (FreeData && (tmpItem != nullptr) &&
            (static_cast<uintptr_t>(reinterpret_cast<uintptr_t>(tmpItem->Data)) !=
             static_cast<uintptr_t>(reinterpret_cast<uintptr_t>(tmpItem))))
        {
            while (tmpItem != nullptr)
            {
                pDLITEM tmpItemToFree = tmpItem;
                if (IsDynamicMemory(tmpItem->Data)) free(tmpItem->Data);
                tmpItem = tmpItem->Next;
                free(tmpItemToFree);
            }
        }
        else
        {
            while (tmpItem != nullptr)
            {
                pDLITEM tmpItemToFree = tmpItem;
                tmpItem = tmpItem->Next;
                free(tmpItemToFree);
            }
        }
        if (IsDynamicMemory(DList)) free(DList);
        else __secure_memset(DList, 0x00, sizeof(TDLIST));

        __restore_interrupts(intflags);
    }
    return nullptr;
}

boolean DL_Clear(pDLIST DList, boolean FreeData)
{
    if (DList == nullptr) return false;

    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DList->First;

    if (FreeData && (tmpItem != nullptr) &&
        (reinterpret_cast<uintptr_t>(tmpItem->Data) != reinterpret_cast<uintptr_t>(tmpItem)))
    {
        while (tmpItem != nullptr)
        {
            pDLITEM tmpItemToFree = tmpItem;
            if (IsDynamicMemory(tmpItem->Data)) free(tmpItem->Data);
            tmpItem = tmpItem->Next;
            free(tmpItemToFree);
        }
    }
    else
    {
        while (tmpItem != nullptr)
        {
            pDLITEM tmpItemToFree = tmpItem;
            tmpItem = tmpItem->Next;
            free(tmpItemToFree);
        }
    }
    __secure_memset(DList, 0x00, sizeof(TDLIST));
    __restore_interrupts(intflags);
    return true;
}

uint32_t DL_GetItemsCount(pDLIST DList)
{
    if (DList == nullptr) return 0;
    uint32_t intflags = __disable_interrupts();
    uint32_t n        = DList->Count;
    __restore_interrupts(intflags);
    return n;
}

pDLITEM DL_GetFirstItem(pDLIST DList)
{
    pDLITEM Item = nullptr;
    if (DList != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        Item = DList->First;
        __restore_interrupts(intflags);
    }
    return Item;
}

pDLITEM DL_GetLastItem(pDLIST DList)
{
    pDLITEM Item = nullptr;
    if (DList != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        Item = DList->Last;
        __restore_interrupts(intflags);
    }
    return Item;
}

pDLITEM DL_GetPrevItem(pDLITEM LItem)
{
    pDLITEM Item = nullptr;
    if (LItem != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        Item = LItem->Prev;
        __restore_interrupts(intflags);
    }
    return Item;
}

pDLITEM DL_GetNextItem(pDLITEM LItem)
{
    pDLITEM Item = nullptr;
    if (LItem != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        Item = LItem->Next;
        __restore_interrupts(intflags);
    }
    return Item;
}

int32_t DL_GetItemIndex(pDLIST DList, pDLITEM Item)
{
    uint32_t intflags = __disable_interrupts();
    int32_t  Result   = DL_IndexOfItem(DList, Item);
    __restore_interrupts(intflags);
    return Result;
}

pDLITEM DL_FindItemByData(pDLIST DList, void *Data, int32_t *Index)
{
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByData(DList, Data, Index);
    __restore_interrupts(intflags);
    return tmpItem;
}

pDLITEM DL_FindItemByDataReverse(pDLIST DList, void *Data, int32_t *Index)
{
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByDataRev(DList, Data, Index);
    __restore_interrupts(intflags);
    return tmpItem;
}

pDLITEM DL_FindItemByIndex(pDLIST DList, uint32_t Index)
{
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByIndex(DList, Index);
    __restore_interrupts(intflags);
    return tmpItem;
}

pDLITEM DL_AddItem(pDLIST DList, void *Data)
{
    if (DList == nullptr) return nullptr;

    pDLITEM tmpItem = static_cast<pDLITEM>(malloc(sizeof(TDLITEM)));
    if (tmpItem != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        tmpItem->Data = Data;
        tmpItem->Next = nullptr;
        if (DList->Last != nullptr)
        {
            tmpItem->Prev   = DList->Last;
            DList->Last->Next = tmpItem;
            DList->Last     = tmpItem;
        }
        else
        {
            tmpItem->Prev = nullptr;
            DList->First  = tmpItem;
            DList->Last   = tmpItem;
        }
        DList->Count++;
        __restore_interrupts(intflags);
    }
    return tmpItem;
}

boolean DL_AddItemPtr(pDLIST DList, pDLITEM Item)
{
    if ((DList == nullptr) || (Item == nullptr)) return false;

    uint32_t intflags = __disable_interrupts();
    Item->Next = nullptr;
    // NOTE: Item->Data is set to self — see NOTE (ajscorp#1#) in original
    Item->Data = Item;

    if (DList->Last != nullptr)
    {
        Item->Prev        = DList->Last;
        DList->Last->Next = Item;
        DList->Last       = Item;
    }
    else
    {
        Item->Prev  = nullptr;
        DList->First = Item;
        DList->Last  = Item;
    }
    DList->Count++;
    __restore_interrupts(intflags);
    return true;
}

pDLITEM DL_AddItemAtIndex(pDLIST DList, uint32_t Index, void *Data)
{
    if (DList == nullptr) return nullptr;

    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = nullptr;

    if (Index >= DList->Count)
    {
        tmpItem = DL_AddItem(DList, Data);
    }
    else
    {
        pDLITEM NewIndexItem = DL_ItemByIndex(DList, Index);
        if (NewIndexItem != nullptr)
        {
            tmpItem = static_cast<pDLITEM>(malloc(sizeof(TDLITEM)));
            if (tmpItem != nullptr)
            {
                tmpItem->Data = Data;
                if (NewIndexItem->Prev != nullptr)
                    NewIndexItem->Prev->Next = tmpItem;
                else
                    DList->First = tmpItem;
                tmpItem->Prev       = NewIndexItem->Prev;
                tmpItem->Next       = NewIndexItem;
                NewIndexItem->Prev  = tmpItem;
                DList->Count++;
            }
        }
    }
    __restore_interrupts(intflags);
    return tmpItem;
}

boolean DL_AddItemAtIndexPtr(pDLIST DList, uint32_t Index, pDLITEM ItemToInsert)
{
    if (DList == nullptr) return false;

    uint32_t intflags = __disable_interrupts();
    boolean  Result   = false;

    if (Index >= DList->Count)
    {
        Result = DL_AddItemPtr(DList, ItemToInsert);
    }
    else
    {
        pDLITEM NewIndexItem = DL_ItemByIndex(DList, Index);
        if (NewIndexItem != nullptr)
        {
            ItemToInsert->Data = ItemToInsert;  // NOTE (ajscorp#1#)
            if (NewIndexItem->Prev != nullptr)
                NewIndexItem->Prev->Next = ItemToInsert;
            else
                DList->First = ItemToInsert;
            ItemToInsert->Prev  = NewIndexItem->Prev;
            ItemToInsert->Next  = NewIndexItem;
            NewIndexItem->Prev  = ItemToInsert;
            DList->Count++;
            Result = true;
        }
    }
    __restore_interrupts(intflags);
    return Result;
}

pDLITEM DL_InsertItemBefore(pDLIST DList, pDLITEM Item, void *Data)
{
    if (DList == nullptr) return nullptr;
    if (Item == nullptr)  return DL_AddItem(DList, Data);

    pDLITEM tmpItem = static_cast<pDLITEM>(malloc(sizeof(TDLITEM)));
    if (tmpItem != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        tmpItem->Data  = Data;
        tmpItem->Next  = Item;
        tmpItem->Prev  = Item->Prev;
        Item->Prev     = tmpItem;
        if (tmpItem->Prev == nullptr) DList->First = tmpItem;
        else tmpItem->Prev->Next = tmpItem;
        DList->Count++;
        __restore_interrupts(intflags);
    }
    return tmpItem;
}

boolean DL_InsertItemBeforePtr(pDLIST DList, pDLITEM BaseItem, pDLITEM ItemToInsert)
{
    if (DList == nullptr)    return false;
    if (BaseItem == nullptr) return DL_AddItemPtr(DList, ItemToInsert);

    uint32_t intflags = __disable_interrupts();
    ItemToInsert->Data = ItemToInsert;  // NOTE (ajscorp#1#)
    ItemToInsert->Next = BaseItem;
    ItemToInsert->Prev = BaseItem->Prev;
    BaseItem->Prev     = ItemToInsert;
    if (ItemToInsert->Prev == nullptr) DList->First = ItemToInsert;
    else ItemToInsert->Prev->Next = ItemToInsert;
    DList->Count++;
    __restore_interrupts(intflags);
    return true;
}

pDLITEM DL_InsertItemAfter(pDLIST DList, pDLITEM Item, void *Data)
{
    if (DList == nullptr) return nullptr;
    if (Item == nullptr)  return DL_AddItem(DList, Data);

    pDLITEM tmpItem = static_cast<pDLITEM>(malloc(sizeof(TDLITEM)));
    if (tmpItem != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        tmpItem->Data  = Data;
        tmpItem->Prev  = Item;
        tmpItem->Next  = Item->Next;
        Item->Next     = tmpItem;
        if (tmpItem->Next == nullptr) DList->Last = tmpItem;
        else tmpItem->Next->Prev = tmpItem;
        DList->Count++;
        __restore_interrupts(intflags);
    }
    return tmpItem;
}

boolean DL_InsertItemAfterPtr(pDLIST DList, pDLITEM BaseItem, pDLITEM ItemToInsert)
{
    if (DList == nullptr)    return false;
    if (BaseItem == nullptr) return DL_AddItemPtr(DList, ItemToInsert);

    uint32_t intflags = __disable_interrupts();
    ItemToInsert->Data = ItemToInsert;  // NOTE (ajscorp#1#)
    ItemToInsert->Prev = BaseItem;
    ItemToInsert->Next = BaseItem->Next;
    BaseItem->Next     = ItemToInsert;
    if (ItemToInsert->Next == nullptr) DList->Last = ItemToInsert;
    else ItemToInsert->Next->Prev = ItemToInsert;
    DList->Count++;
    __restore_interrupts(intflags);
    return true;
}

boolean DL_ExcludeItem(pDLIST DList, pDLITEM Item)
{
    boolean  Result   = false;
    uint32_t intflags = __disable_interrupts();

    if ((DList != nullptr) && (Item != nullptr))
    {
        if (Item->Prev != nullptr) Item->Prev->Next = Item->Next;
        else                       DList->First     = Item->Next;

        if (Item->Next != nullptr) Item->Next->Prev = Item->Prev;
        else                       DList->Last      = Item->Prev;

        DList->Count--;
        Result = true;
    }
    __restore_interrupts(intflags);
    return Result;
}

boolean DL_DeleteItem(pDLIST DList, pDLITEM Item)
{
    uint32_t intflags = __disable_interrupts();
    boolean  Result   = DL_ExcludeItem(DList, Item);
    if (Result) free(Item);
    __restore_interrupts(intflags);
    return Result;
}

boolean DL_DeleteItemByData(pDLIST DList, void *Data)
{
    boolean  Result   = false;
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByData(DList, Data, nullptr);

    if (tmpItem != nullptr)
    {
        if (tmpItem->Prev != nullptr) tmpItem->Prev->Next = tmpItem->Next;
        else                          DList->First        = tmpItem->Next;

        if (tmpItem->Next != nullptr) tmpItem->Next->Prev = tmpItem->Prev;
        else                          DList->Last         = tmpItem->Prev;

        DList->Count--;
        free(tmpItem);
        Result = true;
    }
    __restore_interrupts(intflags);
    return Result;
}

boolean DL_DeleteItemByIndex(pDLIST DList, uint32_t Index)
{
    boolean  Result   = false;
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByIndex(DList, Index);

    if (tmpItem != nullptr)
    {
        if (tmpItem->Prev != nullptr) tmpItem->Prev->Next = tmpItem->Next;
        else                          DList->First        = tmpItem->Next;

        if (tmpItem->Next != nullptr) tmpItem->Next->Prev = tmpItem->Prev;
        else                          DList->Last         = tmpItem->Prev;

        DList->Count--;
        free(tmpItem);
        Result = true;
    }
    __restore_interrupts(intflags);
    return Result;
}

boolean DL_DeleteFirstItem(pDLIST DList)
{
    boolean Result = false;
    if (DList != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        pDLITEM  tmpItem  = DList->First;

        if (tmpItem != nullptr)
        {
            DList->First = tmpItem->Next;
            if (tmpItem->Next != nullptr) tmpItem->Next->Prev = nullptr;
            else                          DList->Last         = nullptr;
            DList->Count--;
            free(tmpItem);
            Result = true;
        }
        __restore_interrupts(intflags);
    }
    return Result;
}

boolean DL_DeleteLastItem(pDLIST DList)
{
    boolean Result = false;
    if (DList != nullptr)
    {
        uint32_t intflags = __disable_interrupts();
        pDLITEM  tmpItem  = DList->Last;

        if (tmpItem != nullptr)
        {
            DList->Last = tmpItem->Prev;
            if (tmpItem->Prev != nullptr) tmpItem->Prev->Next = nullptr;
            else                          DList->First        = nullptr;
            DList->Count--;
            free(tmpItem);
            Result = true;
        }
        __restore_interrupts(intflags);
    }
    return Result;
}

boolean DL_MoveItemToIndex(pDLIST DList, uint32_t Index, pDLITEM Item)
{
    boolean  Result   = false;
    uint32_t intflags = __disable_interrupts();
    int32_t  OldIndex = DL_IndexOfItem(DList, Item);

    if (OldIndex != -1)
    {
        if (Index >= DList->Count) Index = DList->Count - 1;
        if (static_cast<uint32_t>(OldIndex) != Index)
        {
            pDLITEM NewIndexItem = DL_ItemByIndex(DList, Index);
            if (NewIndexItem != nullptr)
            {
                /* Unlink from old position */
                if (Item->Prev != nullptr) Item->Prev->Next = Item->Next;
                else                       DList->First     = Item->Next;

                if (Item->Next != nullptr) Item->Next->Prev = Item->Prev;
                else                       DList->Last      = Item->Prev;

                /* Insert at new position */
                if (static_cast<uint32_t>(OldIndex) > Index)
                {
                    if (NewIndexItem->Prev != nullptr) NewIndexItem->Prev->Next = Item;
                    else                               DList->First             = Item;
                    Item->Prev         = NewIndexItem->Prev;
                    Item->Next         = NewIndexItem;
                    NewIndexItem->Prev = Item;
                }
                else
                {
                    if (NewIndexItem->Next != nullptr) NewIndexItem->Next->Prev = Item;
                    else                               DList->Last              = Item;
                    Item->Prev         = NewIndexItem;
                    Item->Next         = NewIndexItem->Next;
                    NewIndexItem->Next = Item;
                }
            }
        }
        Result = true;
    }
    __restore_interrupts(intflags);
    return Result;
}

boolean DL_ReplaceItemData(pDLIST DList, void *OldData, void *NewData)
{
    boolean  Result   = false;
    uint32_t intflags = __disable_interrupts();
    pDLITEM  tmpItem  = DL_ItemByData(DList, OldData, nullptr);

    if (tmpItem != nullptr)
    {
        tmpItem->Data = NewData;
        Result = true;
    }
    __restore_interrupts(intflags);
    return Result;
}
