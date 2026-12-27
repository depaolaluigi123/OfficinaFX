// OfficinaFX - the private part common to NamSlot::Impl and IrSlot::Impl. GPLv3.
#pragma once

#include "SlotCore.h"

namespace ofx::rig::detail
{
/** Creates the core of `owner` (a NamSlot or IrSlot) and registers it with the shared loader thread.
    onChange is delivered on the message thread, and not at all once the owner is gone. */
template <typename Owner, typename ImplType>
void initialiseSlot (Owner& owner, const std::shared_ptr<ImplType>& impl, SlotCore::Loader loader)
{
    impl->owner = &owner;
    std::weak_ptr<ImplType> weak = impl;
    impl->core = std::make_shared<SlotCore> (std::move (loader), [weak]
    {
        juce::MessageManager::callAsync ([weak]
        {
            if (auto p = weak.lock())
                if (p->owner != nullptr && p->owner->onChange)
                    p->owner->onChange();
        });
    });
    impl->thread->add (impl->core);
}
} // namespace ofx::rig::detail
