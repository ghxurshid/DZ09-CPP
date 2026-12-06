// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 AJScorp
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
 * Filesystem block cache — C++ translation.
 *
 * Design Patterns:
 *   Cache (LRU) — most-recently-used block is kept at head of the intrusive
 *   list; when the cache is full the last (LRU) block is evicted first.
 *
 * SOLID:
 *   SRP — owns block-cache lifecycle and LRU eviction only.
 *   OCP — block size and max-blocks count are runtime parameters; no source
 *         change needed to adapt for different storage geometries.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "fscache.h"

static pFCBLOCK FSC_FindBlock(pFSCACHE Cache, uint32_t BlockIndex)
{
    pDLITEM tmpBlockItem = DL_GetFirstItem(&Cache->BlockList);

    while (tmpBlockItem != nullptr)
    {
        if (reinterpret_cast<pFCBLOCK>(tmpBlockItem)->BlockIndex == BlockIndex) break;
        tmpBlockItem = DL_GetNextItem(tmpBlockItem);
    }
    return reinterpret_cast<pFCBLOCK>(tmpBlockItem);
}

FSC& Fsc = FSC::GetInstance();

pFSCACHE FSC::Create(uint32_t BlockSize, uint32_t MaxBlocksCount)
{
    pFSCACHE NewFSCache = nullptr;

    if (BlockSize)
    {
        NewFSCache = static_cast<pFSCACHE>(malloc(sizeof(TFSCACHE)));
        if (NewFSCache != nullptr)
        {
            memset(NewFSCache, 0x00, sizeof(TFSCACHE));

            NewFSCache->BlockSize      = BlockSize;
            NewFSCache->MaxBlocksCount = min(static_cast<uint32_t>(FSCACHEMAXBLOCKS), MaxBlocksCount);
        }
    }
    return NewFSCache;
}

pFSCACHE FSC::Destroy(pFSCACHE Cache)
{
    if (Cache != nullptr)
    {
        if (DL_GetItemsCount(&Cache->BlockList))
            DL_Delete(&Cache->BlockList, false);
        if (IsDynamicMemory(Cache)) free(Cache);
    }
    return nullptr;
}

boolean FSC::Invalidate(pFSCACHE Cache, TFSCCMD Command, uint32_t BlockIndex)
{
    boolean Result = false;

    if (Cache != nullptr)
    {
        switch (Command)
        {
        case FSC_INVALIDATEALL:
            while (DL_GetItemsCount(&Cache->BlockList))
                DL_DeleteFirstItem(&Cache->BlockList);
            Result = true;
            break;

        case FSC_INVALIDATEBLOCK:
        {
            pFCBLOCK tmpBlock = FSC_FindBlock(Cache, BlockIndex);

            if (tmpBlock != nullptr)
            {
                Result = DL_ExcludeItem(&Cache->BlockList, &tmpBlock->ListHeader);
                free(tmpBlock);
            }
        }
        break;
        }
    }
    return Result;
}

boolean FSC::StoreDataBlock(pFSCACHE Cache, uint32_t BlockIndex, void *Data)
{
    boolean Result = false;

    if ((Cache != nullptr) && (Data != nullptr))
    {
        pFCBLOCK DataBlock = FSC_FindBlock(Cache, BlockIndex);

        if (DataBlock != nullptr)
        {
            memcpy(DataBlock->BlockData, Data, Cache->BlockSize);
            Result = DL_MoveItemToIndex(&Cache->BlockList, 0, &DataBlock->ListHeader);
        }
        else
        {
            DataBlock = static_cast<pFCBLOCK>(malloc(sizeof(TFCBLOCK) + Cache->BlockSize));
            if (DataBlock != nullptr)
            {
                while (DL_GetItemsCount(&Cache->BlockList) >= Cache->MaxBlocksCount)
                {
                    pDLITEM tmpItem = DL_GetLastItem(&Cache->BlockList);

                    if (tmpItem == nullptr) break;
                    DL_DeleteItem(&Cache->BlockList, tmpItem);
                }
                memcpy(DataBlock->BlockData, Data, Cache->BlockSize);
                DataBlock->BlockIndex = BlockIndex;
                Result = DL_AddItemAtIndexPtr(&Cache->BlockList, 0, &DataBlock->ListHeader);
            }
        }
    }
    return Result;
}

void *FSC::GetDataBlock(pFSCACHE Cache, uint32_t BlockIndex)
{
    pFCBLOCK DataBlock;

    if ((Cache != nullptr) &&
        ((DataBlock = FSC_FindBlock(Cache, BlockIndex)) != nullptr))
        return DataBlock->BlockData;
    else return nullptr;
}
