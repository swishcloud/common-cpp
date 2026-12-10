#include <CoreServices/CoreServices.h>
#include <monitor.h>
#include <common.h>
#include <thread>
#include <atomic>

namespace common
{
    namespace monitor
    {
        static FSEventStreamRef event_stream = nullptr;
        static CFRunLoopRef run_loop = nullptr;
        static std::thread *watch_thread = nullptr;
        static std::atomic<bool> running{false};

        static void fsevents_callback(
            ConstFSEventStreamRef /*streamRef*/,
            void *clientCallBackInfo,
            size_t numEvents,
            void *eventPaths,
            const FSEventStreamEventFlags eventFlags[],
            const FSEventStreamEventId /*eventIds*/[])
        {
            auto *mon = static_cast<darwin_monitor *>(clientCallBackInfo);
            if (!mon || !mon->onchange_cb)
            {
                return;
            }

            char **paths = static_cast<char **>(eventPaths);
            for (size_t i = 0; i < numEvents; ++i)
            {
                auto c = new common::monitor::change();
                c->path = paths[i];
                FSEventStreamEventFlags flags = eventFlags[i];

                if (flags & kFSEventStreamEventFlagItemCreated)
                {
                    c->ct = change_type::added;
                }
                else if (flags & kFSEventStreamEventFlagItemRemoved)
                {
                    c->ct = change_type::removed;
                }
                else if (flags & kFSEventStreamEventFlagItemRenamed)
                {
                    c->ct = change_type::renamed;
                }
                else if (flags & (kFSEventStreamEventFlagItemModified |
                                  kFSEventStreamEventFlagItemInodeMetaMod |
                                  kFSEventStreamEventFlagItemChangeOwner |
                                  kFSEventStreamEventFlagItemXattrMod))
                {
                    c->ct = change_type::modified;
                }
                else
                {
                    c->ct = change_type::unknown;
                }

                mon->onchange_cb(c, mon->obj);
            }
        }

        darwin_monitor::darwin_monitor() = default;

        darwin_monitor::~darwin_monitor()
        {
            running = false;
            if (run_loop != nullptr)
            {
                CFRunLoopStop(run_loop);
            }
            if (watch_thread != nullptr)
            {
                if (watch_thread->joinable())
                {
                    watch_thread->join();
                }
                delete watch_thread;
                watch_thread = nullptr;
            }
            if (event_stream != nullptr)
            {
                FSEventStreamStop(event_stream);
                FSEventStreamInvalidate(event_stream);
                FSEventStreamRelease(event_stream);
                event_stream = nullptr;
            }
            run_loop = nullptr;
        }

        void darwin_monitor::watch(std::string path_to_watch)
        {
            this->path_to_watch = path_to_watch;

            CFStringRef cf_path = CFStringCreateWithCString(
                kCFAllocatorDefault,
                path_to_watch.c_str(),
                kCFStringEncodingUTF8);
            if (!cf_path)
            {
                common::throw_exception("CFStringCreateWithCString failed");
            }

            CFArrayRef paths_to_watch = CFArrayCreate(
                kCFAllocatorDefault,
                reinterpret_cast<const void **>(&cf_path),
                1,
                &kCFTypeArrayCallBacks);
            CFRelease(cf_path);

            if (!paths_to_watch)
            {
                common::throw_exception("CFArrayCreate failed");
            }

            FSEventStreamContext ctx = {0, this, nullptr, nullptr, nullptr};
            event_stream = FSEventStreamCreate(
                kCFAllocatorDefault,
                &fsevents_callback,
                &ctx,
                paths_to_watch,
                kFSEventStreamEventIdSinceNow,
                0.1,
                kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer);
            CFRelease(paths_to_watch);

            if (!event_stream)
            {
                common::throw_exception("FSEventStreamCreate failed");
            }
        }

        void darwin_monitor::read_async(onchange onchange, void *obj)
        {
            this->onchange_cb = onchange;
            this->obj = obj;
            running = true;

            watch_thread = new std::thread([]() {
                run_loop = CFRunLoopGetCurrent();
                FSEventStreamScheduleWithRunLoop(event_stream, run_loop, kCFRunLoopDefaultMode);
                FSEventStreamStart(event_stream);
                CFRunLoopRun();
            });
        }
    } // namespace monitor
} // namespace common
