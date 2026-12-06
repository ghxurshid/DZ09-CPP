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
 * RemoteHub — see remotehub.h.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "remotehub.h"
#include "vibrator.h"
#include "settings.h"

RemoteHub& Hub = RemoteHub::GetInstance();

namespace
{
    typedef struct { int8_t Dev; uint8_t Cmd; int16_t Arg; } TSTEP;
    typedef struct { const char *Name; uint8_t N; TSTEP Step[RH_SCENE_STEPS]; } TSCENE;

    /* Device indices of the demo inventory (Initialize). */
    enum { D_CAR, D_TV, D_AC, D_LIGHT, D_GATE, D_SPEAKER };

    const TSCENE Scenes[] =
    {
        { "Away",  5, { { D_CAR, RC_LOCK, 0 }, { D_LIGHT, RC_POWER, 0 }, { D_TV, RC_POWER, 0 },
                        { D_AC, RC_POWER, 0 }, { D_GATE, RC_CLOSE, 0 } } },
        { "Home",  5, { { D_GATE, RC_OPEN, 0 }, { D_LIGHT, RC_POWER, 1 }, { D_LIGHT, RC_LEVEL, 80 },
                        { D_AC, RC_POWER, 1 }, { D_AC, RC_LEVEL, 22 } } },
        { "Movie", 4, { { D_LIGHT, RC_LEVEL, 15 }, { D_LIGHT, RC_LEVEL2, 0 }, { D_TV, RC_POWER, 1 },
                        { D_SPEAKER, RC_POWER, 1 } } },
        { "Night", 4, { { D_TV, RC_POWER, 0 }, { D_LIGHT, RC_POWER, 0 }, { D_AC, RC_LEVEL, 24 },
                        { D_CAR, RC_LOCK, 0 } } },
    };
    const int32_t NSCENES = static_cast<int32_t>(sizeof(Scenes) / sizeof(Scenes[0]));

    const char *const ClimateModes[3] = { "Cool", "Heat", "Auto" };
    const char *const LightTones[3]   = { "Warm", "Day", "Cool" };

    void Put(char *Buf, uint32_t Size, const char *s)
    {
        uint32_t n = 0;
        while ((n < Size) && Buf[n]) ++n;
        while (s && *s && (n + 1 < Size)) Buf[n++] = *s++;
        if (n < Size) Buf[n] = 0;
    }

    void PutInt(char *Buf, uint32_t Size, int32_t v)
    {
        char t[12], r[12];
        int32_t n = 0, k = 0;
        uint32_t u = (v < 0) ? static_cast<uint32_t>(-v) : static_cast<uint32_t>(v);
        do { r[n++] = static_cast<char>('0' + (u % 10u)); u /= 10u; } while (u != 0u);
        if (v < 0) t[k++] = '-';
        while (n > 0) t[k++] = r[--n];
        t[k] = 0;
        Put(Buf, Size, t);
    }

    int32_t Clamp(int32_t v, int32_t lo, int32_t hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }
}

/*============================================================================
 * Setup
 *============================================================================*/
void RemoteHub::Initialize()
{
    static const struct { const char *Name, *Room; uint8_t Type, Signal; boolean Online, Fav, Power, Locked;
                          int16_t L1, L2; uint8_t Mode; } Inv[RH_MAX_DEVICES] =
    {
        { "Car",     "Drive",   RDT_CAR,     90, true,  true,  false, true,   0,  0, 0 },
        { "TV",      "Living",  RDT_TV,      95, true,  true,  false, false, 12,  5, 0 },
        { "Climate", "Living",  RDT_CLIMATE, 85, true,  false, true,  false, 22,  2, 0 },
        { "Lights",  "Living",  RDT_LIGHT,   90, true,  true,  true,  false, 70,  1, 0 },
        { "Gate",    "Yard",    RDT_GATE,    30, true,  false, false, false,  0,  0, 0 },
        { "Speaker", "Kitchen", RDT_SPEAKER,  0, false, false, false, false, 30,  0, 0 },
    };
    memset(Dev, 0, sizeof(Dev));
    memset(Pend, 0, sizeof(Pend));
    NDev = RH_MAX_DEVICES;
    for (int32_t i = 0; i < NDev; ++i)
    {
        TRDEVICE &d = Dev[i];
        d.Name = Inv[i].Name;   d.Room = Inv[i].Room;     d.Type = Inv[i].Type;
        d.Signal = Inv[i].Signal; d.Online = Inv[i].Online; d.Favorite = Inv[i].Fav;
        d.Power = Inv[i].Power; d.Locked = Inv[i].Locked;
        d.Level = Inv[i].L1;    d.Level2 = Inv[i].L2;     d.Mode = Inv[i].Mode;
        d.LastUsed = static_cast<uint32_t>(NDev - i);      /* car most recent */
    }
    Stamp = static_cast<uint32_t>(NDev);
    Seed  = Usc.GetCurrentTicks() | 1u;
    NLog  = 0;
    NBackup = -1;
    NUnseen = 0;
    UndoValid = false;
    if (Timer == nullptr) Timer = Lrt.Create(20, &RemoteHub::OnTimer, static_cast<TMRFLAGS>(TF_AUTOREPEAT));
}

/*============================================================================
 * Devices
 *============================================================================*/
int32_t RemoteHub::Count() const              { return NDev; }
TRDEVICE &RemoteHub::Device(int32_t i)        { return Dev[Clamp(i, 0, NDev - 1)]; }

int32_t RemoteHub::OnlineCount() const
{
    int32_t n = 0;
    for (int32_t i = 0; i < NDev; ++i) if (Dev[i].Online) ++n;
    return n;
}

boolean RemoteHub::IsActive(int32_t i) const
{
    const TRDEVICE &d = Dev[Clamp(i, 0, NDev - 1)];
    if (!d.Online) return false;
    switch (d.Type)
    {
    case RDT_CAR:  return !d.Locked || d.Power;
    case RDT_GATE: return (d.Level > 0) || (d.Mode != 0);
    default:       return d.Power;
    }
}

void RemoteHub::StateText(int32_t i, char *Buf, uint32_t Size) const
{
    const TRDEVICE &d = Dev[Clamp(i, 0, NDev - 1)];
    Buf[0] = 0;
    if (!d.Online) { Put(Buf, Size, "Offline"); return; }
    switch (d.Type)
    {
    case RDT_CAR:
        Put(Buf, Size, d.Power ? "Running" : (d.Locked ? "Locked" : "Open"));
        break;
    case RDT_TV:
        if (!d.Power) Put(Buf, Size, "Off");
        else if (d.Muted) Put(Buf, Size, "Muted");
        else { Put(Buf, Size, "Vol "); PutInt(Buf, Size, d.Level); }
        break;
    case RDT_CLIMATE:
        if (!d.Power) Put(Buf, Size, "Off");
        else { Put(Buf, Size, ClimateModes[d.Mode % 3]); Put(Buf, Size, " "); PutInt(Buf, Size, d.Level); }
        break;
    case RDT_LIGHT:
        if (!d.Power) Put(Buf, Size, "Off");
        else { PutInt(Buf, Size, d.Level); Put(Buf, Size, "%"); }
        break;
    case RDT_GATE:
        if      (d.Mode == 1)     Put(Buf, Size, "Opening");
        else if (d.Mode == 2)     Put(Buf, Size, "Closing");
        else if (d.Level >= 100)  Put(Buf, Size, "Open");
        else if (d.Level <= 0)    Put(Buf, Size, "Closed");
        else { PutInt(Buf, Size, d.Level); Put(Buf, Size, "% open"); }
        break;
    default:
        Put(Buf, Size, d.Power ? "Playing" : "Paused");
        break;
    }
}

void RemoteHub::SetFavorite(int32_t i, boolean f)
{
    Device(i).Favorite = f;
    Notify(RDE_CHANGED, i, RC_COUNT, 0);
}

/*============================================================================
 * State transitions
 *============================================================================*/
void RemoteHub::Apply(TRDEVICE &d, uint32_t Cmd, int32_t Arg)
{
    switch (Cmd)
    {
    case RC_POWER:  d.Power  = (Arg != 0); break;
    case RC_LOCK:   d.Locked = true;  break;
    case RC_UNLOCK: d.Locked = false; break;
    case RC_MUTE:   d.Muted  = (Arg != 0); break;
    case RC_MODE:   d.Mode   = static_cast<uint8_t>(Arg % 3); break;
    case RC_LEVEL:
        switch (d.Type)
        {
        case RDT_TV:      d.Level = static_cast<int16_t>(Clamp(Arg, 0, 40));   break;
        case RDT_CLIMATE: d.Level = static_cast<int16_t>(Clamp(Arg, 16, 30));  break;
        default:          d.Level = static_cast<int16_t>(Clamp(Arg, 0, 100));  break;
        }
        break;
    case RC_LEVEL2:
        switch (d.Type)
        {
        case RDT_TV:      d.Level2 = static_cast<int16_t>(Clamp(Arg, 1, 99)); break;
        case RDT_CLIMATE: d.Level2 = static_cast<int16_t>(Clamp(Arg, 1, 3));  break;
        default:          d.Level2 = static_cast<int16_t>(Clamp(Arg, 0, 2));  break;
        }
        break;
    case RC_KEY:
        if (Arg == RK_VOL_UP)   { Apply(d, RC_LEVEL, d.Level + 1); d.Muted = false; }
        if (Arg == RK_VOL_DOWN) Apply(d, RC_LEVEL, d.Level - 1);
        if (Arg == RK_CH_UP)    d.Level2 = static_cast<int16_t>((d.Level2 >= 99) ? 1 : d.Level2 + 1);
        if (Arg == RK_CH_DOWN)  d.Level2 = static_cast<int16_t>((d.Level2 <= 1) ? 99 : d.Level2 - 1);
        break;
    case RC_OPEN:   d.Mode = 1; break;
    case RC_CLOSE:  d.Mode = 2; break;
    case RC_STOP:   d.Mode = 0; d.Level = static_cast<int16_t>(Clamp(Arg, 0, 100)); break;
    default:        break;                          /* momentary commands      */
    }
}

void RemoteHub::Finalize(TRDEVICE &d, uint32_t Cmd, int32_t)
{
    if (Cmd == RC_OPEN)    { d.Level = 100; d.Mode = 0; }
    if (Cmd == RC_CLOSE)   { d.Level = 0;   d.Mode = 0; }
    if (Cmd == RC_CONNECT) { d.Online = true; d.Signal = 80; }
}

void RemoteHub::Rollback(TRDEVICE &d, const TRDEVICE &s, uint32_t Cmd)
{
    /* Undo only what this command changed — other commands to the same
     * device may have landed meanwhile. */
    switch (Cmd)
    {
    case RC_POWER:  d.Power  = s.Power;  break;
    case RC_LOCK:
    case RC_UNLOCK: d.Locked = s.Locked; break;
    case RC_MUTE:   d.Muted  = s.Muted;  break;
    case RC_MODE:   d.Mode   = s.Mode;   break;
    case RC_LEVEL:  d.Level  = s.Level;  break;
    case RC_LEVEL2: d.Level2 = s.Level2; break;
    case RC_KEY:    d.Level  = s.Level; d.Level2 = s.Level2; d.Muted = s.Muted; break;
    case RC_OPEN:
    case RC_CLOSE:
    case RC_STOP:   d.Mode   = s.Mode; d.Level = s.Level; break;
    default:        break;
    }
}

/*============================================================================
 * Sending
 *============================================================================*/
uint32_t RemoteHub::Latency(const TRDEVICE &d, uint32_t Cmd) const
{
    if ((Cmd == RC_OPEN) || (Cmd == RC_CLOSE)) return 2500;     /* door travel  */
    if (Cmd == RC_CONNECT) return 1400;
    if (Cmd == RC_KEY)     return 60;
    return 150u + static_cast<uint32_t>(100 - d.Signal) * 3u;
}

boolean RemoteHub::Send(int32_t DevIdx, uint32_t Cmd, int32_t Arg)
{
    if ((DevIdx < 0) || (DevIdx >= NDev) || (Cmd >= RC_UNDO)) return false;
    TRDEVICE &d = Dev[DevIdx];
    d.LastUsed = ++Stamp;

    if (!d.Online && (Cmd != RC_CONNECT))
    {
        AddLog(DevIdx, Cmd, Arg, false);
        HapticFail();
        Notify(RDE_FAILED, DevIdx, Cmd, Arg);
        return false;
    }

    /* Latest wins: retarget a level change that is still in flight. */
    if ((Cmd == RC_LEVEL) || (Cmd == RC_LEVEL2) || (Cmd == RC_STOP))
    {
        if (Cmd == RC_STOP)
        {
            CancelPending(DevIdx, RC_OPEN);             /* the door halts here */
            CancelPending(DevIdx, RC_CLOSE);
        }
        for (uint32_t i = 0; i < RH_PENDING_MAX; ++i)
            if (Pend[i].Used && (Pend[i].Dev == DevIdx) && (Pend[i].Cmd == Cmd))
            {
                Pend[i].Arg = static_cast<int16_t>(Arg);
                Pend[i].Due = NowMs() + Latency(d, Cmd);
                Apply(d, Cmd, Arg);
                Notify(RDE_CHANGED, DevIdx, Cmd, Arg);
                return true;
            }
    }

    /* A reversed door supersedes the travel still in flight. */
    if (Cmd == RC_OPEN)  CancelPending(DevIdx, RC_CLOSE);
    if (Cmd == RC_CLOSE) CancelPending(DevIdx, RC_OPEN);

    TPENDING *p = nullptr;
    for (uint32_t i = 0; i < RH_PENDING_MAX; ++i)
        if (!Pend[i].Used) { p = &Pend[i]; break; }
    if (p == nullptr)
    {
        AddLog(DevIdx, Cmd, Arg, false);                    /* radio queue full */
        HapticFail();
        Notify(RDE_FAILED, DevIdx, Cmd, Arg);
        return false;
    }

    p->Used  = true;
    p->Dev   = static_cast<uint8_t>(DevIdx);
    p->Cmd   = static_cast<uint8_t>(Cmd);
    p->Arg   = static_cast<int16_t>(Arg);
    p->Token = NextToken++;
    p->Snap  = d;
    p->Due   = NowMs() + Latency(d, Cmd);
    d.Pending++;
    Apply(d, Cmd, Arg);                                     /* optimistic       */
    Notify(RDE_CHANGED, DevIdx, Cmd, Arg);

    if (Transport != nullptr) Transport(DevIdx, Cmd, Arg, p->Token);
    else if ((Timer != nullptr) && !TimerOn)
    {
        Lrt.Start(Timer);
        TimerOn = true;
    }
    return true;
}

void RemoteHub::CancelPending(int32_t DevIdx, int32_t OnlyCmd)
{
    for (uint32_t i = 0; i < RH_PENDING_MAX; ++i)
    {
        TPENDING &p = Pend[i];
        if (!p.Used || (p.Dev != DevIdx)) continue;
        if ((OnlyCmd >= 0) && (p.Cmd != OnlyCmd)) continue;
        p.Used = false;
        if (Dev[p.Dev].Pending) Dev[p.Dev].Pending--;
    }
}

void RemoteHub::Finish(TPENDING &p, boolean Ok)
{
    const int32_t  i   = p.Dev;
    const uint32_t Cmd = p.Cmd;
    const int32_t  Arg = p.Arg;
    TRDEVICE &d = Dev[i];
    p.Used = false;
    if (d.Pending) d.Pending--;

    if (Ok) Finalize(d, Cmd, Arg);
    else    Rollback(d, p.Snap, Cmd);
    if ((Cmd != RC_KEY) || !Ok) AddLog(i, Cmd, Arg, Ok);    /* keys are too chatty */
    if (!Ok) HapticFail();
    Notify(Ok ? RDE_DONE : RDE_FAILED, i, Cmd, Arg);
    Notify(RDE_CHANGED, i, Cmd, Arg);
}

void RemoteHub::Complete(uint32_t Token, boolean Ok)
{
    for (uint32_t i = 0; i < RH_PENDING_MAX; ++i)
        if (Pend[i].Used && (Pend[i].Token == Token))
        {
            Finish(Pend[i], Ok);
            return;
        }
}

void RemoteHub::OnTimer(pTIMER)
{
    RemoteHub &H = Hub;
    const uint32_t Now = NowMs();
    boolean Any = false;
    for (uint32_t i = 0; i < RH_PENDING_MAX; ++i)
    {
        TPENDING &p = H.Pend[i];
        if (!p.Used) continue;
        if (static_cast<int32_t>(Now - p.Due) < 0) { Any = true; continue; }
        /* Simulated radio: weak links sometimes go unanswered. */
        const TRDEVICE &d = H.Dev[p.Dev];
        const uint32_t FailPct = (p.Cmd == RC_CONNECT) ? 0u : static_cast<uint32_t>(100 - d.Signal) / 3u;
        const boolean  Ok = (p.Cmd == RC_CONNECT) || (d.Online && ((H.Random() % 100u) >= FailPct));
        H.Finish(p, Ok);
    }
    for (uint32_t i = 0; i < RH_PENDING_MAX; ++i) if (H.Pend[i].Used) Any = true;
    if (!Any && H.TimerOn)
    {
        Lrt.Stop(H.Timer);
        H.TimerOn = false;
    }
}

void RemoteHub::SetTransport(pRDTRANSPORT t)  { Transport = t; }

/*============================================================================
 * Scenes & undo
 *============================================================================*/
int32_t RemoteHub::SceneCount() const          { return NSCENES; }
const char *RemoteHub::SceneName(int32_t i) const { return Scenes[Clamp(i, 0, NSCENES - 1)].Name; }

int32_t RemoteHub::RunScene(int32_t i)
{
    const TSCENE &s = Scenes[Clamp(i, 0, NSCENES - 1)];
    memcpy(UndoSnap, Dev, sizeof(Dev));
    UndoValid = true;
    for (uint32_t k = 0; k < s.N; ++k) Send(s.Step[k].Dev, s.Step[k].Cmd, s.Step[k].Arg);
    return s.N;
}

boolean RemoteHub::CanUndo() const              { return UndoValid; }

void RemoteHub::Undo()
{
    if (!UndoValid) return;
    UndoValid = false;
    for (int32_t i = 0; i < NDev; ++i)
    {
        for (uint32_t k = 0; k < RH_PENDING_MAX; ++k)
            if (Pend[k].Used && (Pend[k].Dev == i)) Pend[k].Used = false;
        TRDEVICE &d = Dev[i];
        const TRDEVICE &s = UndoSnap[i];
        d.Pending = 0;
        d.Power = s.Power;  d.Locked = s.Locked; d.Muted = s.Muted;
        d.Mode  = s.Mode;   d.Level  = s.Level;  d.Level2 = s.Level2;
    }
    AddLog(-1, RC_UNDO, 0, true);
    Notify(RDE_CHANGED, -1, RC_UNDO, 0);
}

/*============================================================================
 * Activity log
 *============================================================================*/
void RemoteHub::AddLog(int32_t DevIdx, uint32_t Cmd, int32_t Arg, boolean Ok)
{
    if (NLog < RH_LOG_SIZE) ++NLog;
    for (int32_t k = NLog - 1; k > 0; --k) LogBuf[k] = LogBuf[k - 1];
    const TDATETIME t = Rtc.GetDateTime();
    TRLOG &e = LogBuf[0];
    e.Dev  = static_cast<uint8_t>((DevIdx < 0) ? 0xFF : DevIdx);
    e.Cmd  = static_cast<uint8_t>(Cmd);
    e.Arg  = static_cast<int16_t>(Arg);
    e.Ok   = Ok;
    e.Hour = t.Time.Hour;
    e.Min  = t.Time.Min;
    if (NUnseen < 99) ++NUnseen;
    NBackup = -1;                                   /* new activity: clear-undo expires */
}

int32_t RemoteHub::LogCount() const             { return NLog; }
const TRLOG &RemoteHub::Log(int32_t i) const    { return LogBuf[Clamp(i, 0, RH_LOG_SIZE - 1)]; }
int32_t RemoteHub::Unseen() const               { return NUnseen; }
void    RemoteHub::MarkSeen()                   { NUnseen = 0; }

void RemoteHub::ClearLog()
{
    memcpy(LogBackup, LogBuf, sizeof(LogBuf));
    NBackup = NLog;
    NLog = 0;
    NUnseen = 0;
}

boolean RemoteHub::RestoreLog()
{
    if (NBackup < 0) return false;
    memcpy(LogBuf, LogBackup, sizeof(LogBuf));
    NLog = NBackup;
    NBackup = -1;
    return true;
}

void RemoteHub::LogText(const TRLOG &e, char *Buf, uint32_t Size) const
{
    Buf[0] = 0;
    if (e.Cmd == RC_UNDO) { Put(Buf, Size, "Scene undone"); return; }
    const TRDEVICE &d = Dev[(e.Dev < NDev) ? e.Dev : 0];
    Put(Buf, Size, d.Name);
    Put(Buf, Size, " ");
    switch (e.Cmd)
    {
    case RC_POWER:
        if      (d.Type == RDT_CAR)     Put(Buf, Size, e.Arg ? "Start" : "Stop");
        else if (d.Type == RDT_SPEAKER) Put(Buf, Size, e.Arg ? "Play" : "Pause");
        else                            Put(Buf, Size, e.Arg ? "On" : "Off");
        break;
    case RC_LOCK:    Put(Buf, Size, "Lock");    break;
    case RC_UNLOCK:  Put(Buf, Size, "Unlock");  break;
    case RC_TRUNK:   Put(Buf, Size, "Trunk");   break;
    case RC_FIND:    Put(Buf, Size, "Find");    break;
    case RC_PANIC:   Put(Buf, Size, "Panic");   break;
    case RC_MUTE:    Put(Buf, Size, e.Arg ? "Mute" : "Sound"); break;
    case RC_OPEN:    Put(Buf, Size, "Open");    break;
    case RC_CLOSE:   Put(Buf, Size, "Close");   break;
    case RC_STOP:    Put(Buf, Size, "Stop");    break;
    case RC_CONNECT: Put(Buf, Size, "Link");    break;
    case RC_KEY:     Put(Buf, Size, "Key");     break;
    case RC_MODE:    Put(Buf, Size, ClimateModes[e.Arg % 3]); break;
    case RC_LEVEL:
        if ((d.Type == RDT_TV) || (d.Type == RDT_SPEAKER)) Put(Buf, Size, "Vol ");
        PutInt(Buf, Size, e.Arg);
        if (d.Type == RDT_CLIMATE) Put(Buf, Size, "C");
        if (d.Type == RDT_LIGHT)   Put(Buf, Size, "%");
        break;
    case RC_LEVEL2:
        if      (d.Type == RDT_TV)      { Put(Buf, Size, "Ch ");  PutInt(Buf, Size, e.Arg); }
        else if (d.Type == RDT_CLIMATE) { Put(Buf, Size, "Fan "); PutInt(Buf, Size, e.Arg); }
        else Put(Buf, Size, LightTones[e.Arg % 3]);
        break;
    default: break;
    }
}

/*============================================================================
 * Plumbing
 *============================================================================*/
void RemoteHub::SetListener(pRDLISTENER l)      { Listener = l; }

void RemoteHub::Notify(uint32_t Event, int32_t DevIdx, uint32_t Cmd, int32_t Arg)
{
    if (Listener != nullptr) Listener(Event, DevIdx, Cmd, Arg);
}

uint32_t RemoteHub::Random()
{
    Seed = Seed * 1103515245u + 12345u;
    return (Seed >> 16) & 0x7FFFu;
}

uint32_t RemoteHub::NowMs()
{
    static uint32_t LastUs = 0, Ms = 0, RemUs = 0;
    const uint32_t Us = Usc.GetCurrentTicks();
    RemUs += Us - LastUs;
    LastUs = Us;
    Ms    += RemUs / 1000u;
    RemUs %= 1000u;
    return Ms;
}

void RemoteHub::HapticTick()
{
    if (Cfg.GetVibrationEnabled()) Vib.Buzz(12);
}

void RemoteHub::HapticSuccess()
{
    if (Cfg.GetVibrationEnabled()) Vib.PlayPattern(Vib.PatternDouble, 4, false);
}

void RemoteHub::HapticFail()
{
    if (Cfg.GetVibrationEnabled()) Vib.Buzz(160);
}
