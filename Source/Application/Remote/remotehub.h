/*
* This file is part of the DZ09 project.
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*/
/*---------------------------------------------------------------------------
 * RemoteHub — the universal-remote model: the devices this watch controls,
 * the commands it sends them, scenes, undo and the activity log. No GUI
 * code here; screens observe it through one listener.
 *
 * UX contracts the screens rely on (from smart-home / remote-app practice):
 *   Optimistic UI   Send() applies the expected state at once and returns;
 *                   the transport confirms later. A failure rolls back only
 *                   the fields that command touched and is reported with
 *                   its cause (offline vs. no reply) so the UI can say what
 *                   to do next.
 *   Latest wins     a level change (volume, temperature, brightness) still
 *                   in flight is replaced, not queued — dragging a slider
 *                   sends one command, not fifty.
 *   Reversible      RunScene() snapshots every device first; Undo() puts
 *                   them back (for the snackbar's UNDO).
 *   Visible state   every completed or failed command lands in the log.
 *
 * Transport:
 *   There is no RF / IR / BLE driver on this hardware yet, so by default a
 *   simulated transport answers after a realistic delay: weak-signal
 *   devices sometimes do not reply, offline devices fail at once. A real
 *   driver plugs in with SetTransport() and reports back with Complete().
 *
 * Design Patterns: Singleton, Observer (listener), Command (TRCMD + undo
 * snapshot), Strategy (transport). SOLID: SRP — state + delivery only.
 *---------------------------------------------------------------------------*/
#ifndef _REMOTEHUB_H_
#define _REMOTEHUB_H_

#include "patterns.hpp"

#define RH_MAX_DEVICES      6
#define RH_LOG_SIZE         16
#define RH_PENDING_MAX      8
#define RH_SCENE_STEPS      6

typedef enum tag_RDTYPE
{
    RDT_CAR, RDT_TV, RDT_CLIMATE, RDT_LIGHT, RDT_GATE, RDT_SPEAKER, RDT_COUNT
} TRDTYPE;

typedef enum tag_RCMD
{
    RC_POWER,           /* Arg 0/1: TV, climate, light, speaker play, car engine */
    RC_LOCK, RC_UNLOCK, RC_TRUNK, RC_FIND, RC_PANIC,               /* car        */
    RC_LEVEL,           /* volume · temperature · brightness                  */
    RC_LEVEL2,          /* channel · fan speed · light warmth                 */
    RC_MODE,            /* climate mode                                       */
    RC_KEY,             /* Arg = TRKEY                                        */
    RC_MUTE,            /* Arg 0/1                                            */
    RC_OPEN, RC_CLOSE, RC_STOP,       /* gate; STOP Arg = position % reached   */
    RC_CONNECT,         /* re-establish an offline device                     */
    RC_UNDO,            /* log only                                           */
    RC_COUNT
} TRCMD;

typedef enum tag_RKEY
{
    RK_UP, RK_RIGHT, RK_DOWN, RK_LEFT, RK_OK, RK_BACK, RK_HOME,
    RK_VOL_UP, RK_VOL_DOWN, RK_CH_UP, RK_CH_DOWN, RK_PREV, RK_NEXT
} TRKEY;

typedef enum tag_RDEVENT
{
    RDE_CHANGED,        /* some state changed (optimistic, confirmed, rolled back) */
    RDE_DONE,           /* a command was confirmed                            */
    RDE_FAILED          /* a command failed; Device(i).Online tells why       */
} TRDEVENT;

typedef struct tag_RDEVICE
{
    const char *Name;
    const char *Room;
    uint8_t  Type;
    boolean  Online;
    boolean  Favorite;
    boolean  Power;     /* on / playing / engine running                       */
    boolean  Locked;
    boolean  Muted;
    uint8_t  Signal;    /* 0..100                                              */
    uint8_t  Mode;      /* climate mode; gate motion: 0 idle, 1 opening, 2 closing */
    uint8_t  Pending;   /* commands in flight                                  */
    int16_t  Level;     /* see RC_LEVEL                                        */
    int16_t  Level2;    /* see RC_LEVEL2                                       */
    uint32_t LastUsed;  /* recency stamp (higher = more recent)                */
} TRDEVICE;

typedef struct tag_RLOG
{
    uint8_t  Dev, Cmd;
    int16_t  Arg;
    boolean  Ok;
    uint8_t  Hour, Min;
} TRLOG;

typedef void (*pRDLISTENER)(uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg);
typedef void (*pRDTRANSPORT)(int32_t Dev, uint32_t Cmd, int32_t Arg, uint32_t Token);

class RemoteHub : public Singleton<RemoteHub>
{
    friend class Singleton<RemoteHub>;
public:
    void       Initialize();

    /* devices */
    int32_t    Count() const;
    TRDEVICE  &Device(int32_t i);
    int32_t    OnlineCount() const;
    boolean    IsActive(int32_t i) const;           /* "lit" on a tile         */
    void       StateText(int32_t i, char *Buf, uint32_t Size) const;
    void       SetFavorite(int32_t i, boolean f);

    /* commands — false when it failed immediately (e.g. device offline) */
    boolean    Send(int32_t Dev, uint32_t Cmd, int32_t Arg = 0);

    /* scenes */
    int32_t    SceneCount() const;
    const char *SceneName(int32_t i) const;
    int32_t    RunScene(int32_t i);                 /* → commands sent         */
    boolean    CanUndo() const;
    void       Undo();

    /* activity log, index 0 = newest */
    int32_t    LogCount() const;
    const TRLOG &Log(int32_t i) const;
    void       LogText(const TRLOG &e, char *Buf, uint32_t Size) const;
    void       ClearLog();
    boolean    RestoreLog();                        /* undo the last ClearLog  */
    int32_t    Unseen() const;
    void       MarkSeen();

    /* observer: the visible screen sets it on Show, clears it on Hide */
    void       SetListener(pRDLISTENER l);

    /* transport (nullptr → built-in simulation) */
    void       SetTransport(pRDTRANSPORT t);
    void       Complete(uint32_t Token, boolean Ok);

    /* haptics, honouring the vibration setting */
    static void HapticTick();
    static void HapticSuccess();
    static void HapticFail();

private:
    RemoteHub() = default;

    typedef struct
    {
        boolean  Used;
        uint8_t  Dev, Cmd;
        int16_t  Arg;
        uint32_t Token;
        uint32_t Due;
        TRDEVICE Snap;
    } TPENDING;

    void     Apply(TRDEVICE &d, uint32_t Cmd, int32_t Arg);
    void     Finalize(TRDEVICE &d, uint32_t Cmd, int32_t Arg);
    void     Rollback(TRDEVICE &d, const TRDEVICE &Snap, uint32_t Cmd);
    void     AddLog(int32_t Dev, uint32_t Cmd, int32_t Arg, boolean Ok);
    void     Notify(uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg);
    void     Finish(TPENDING &p, boolean Ok);
    void     CancelPending(int32_t Dev, int32_t OnlyCmd);
    uint32_t Latency(const TRDEVICE &d, uint32_t Cmd) const;
    uint32_t Random();
    static uint32_t NowMs();
    static void OnTimer(pTIMER Timer);

    TRDEVICE     Dev[RH_MAX_DEVICES];
    int32_t      NDev = 0;
    TPENDING     Pend[RH_PENDING_MAX];
    uint32_t     NextToken = 1;
    uint32_t     Stamp = 0;
    uint32_t     Seed = 1;
    TRLOG        LogBuf[RH_LOG_SIZE];
    TRLOG        LogBackup[RH_LOG_SIZE];
    int32_t      NLog = 0, NBackup = -1, NUnseen = 0;
    TRDEVICE     UndoSnap[RH_MAX_DEVICES];
    boolean      UndoValid = false;
    pRDLISTENER  Listener = nullptr;
    pRDTRANSPORT Transport = nullptr;
    pTIMER       Timer = nullptr;
    boolean      TimerOn = false;
};

extern RemoteHub& Hub;

#endif /* _REMOTEHUB_H_ */
