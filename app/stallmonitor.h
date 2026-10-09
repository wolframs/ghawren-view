/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef STALLMONITOR_H
#define STALLMONITOR_H
namespace Gwenview
{
// Diagnostic aid, off unless GHAWREN_STALL_LOG is set. Reports every stretch
// in which the main thread processed no events, with a stack sampled while
// it was stuck. Resolve the frames with: addr2line -Cfpe <binary> <offset>
void startStallMonitor();
}
#endif
