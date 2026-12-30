// OfficinaFX - state of a file held by a NamSlot or an IrSlot. GPLv3.
#pragma once

namespace ofx::rig
{
enum class SlotStatus
{
    None,    // no file set
    Loading, // being read on the loader thread (the previous content, if any, keeps playing)
    Ready,   // loaded
    Missing, // the file does not exist (it stays set: the user can change or remove it)
    Invalid  // wrong extension, unreadable or unsupported content
};
} // namespace ofx::rig
