#import <Foundation/Foundation.h>
#import <Network/Network.h>

#include "platform/ios/ios_net.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <utility>

#include "core/log.h"

// ---------------------------------------------------------------- Files

@interface TTDownload : NSObject <NSURLSessionDataDelegate>
@property(nonatomic) const totoyo::WebRequest* wanted;
@property(nonatomic) BOOL good;
@property(nonatomic, strong) dispatch_semaphore_t over;
@end

@implementation TTDownload

- (void)URLSession:(NSURLSession*)session
              dataTask:(NSURLSessionDataTask*)task
    didReceiveResponse:(NSURLResponse*)response
     completionHandler:(void (^)(NSURLSessionResponseDisposition))answer {
    NSHTTPURLResponse* http = [response isKindOfClass:[NSHTTPURLResponse class]] ? (NSHTTPURLResponse*)response : nil;
    NSString* range = [http valueForHTTPHeaderField:@"Content-Range"];
    const bool fine = http != nil && self.wanted->begin(static_cast<int>(http.statusCode), range != nil ? range.UTF8String : "");
    self.good = fine;
    answer(fine ? NSURLSessionResponseAllow : NSURLSessionResponseCancel);
}

- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data {
    if (!self.good) {
        return;
    }
    // The data may lie in several pieces of memory.
    __block bool fine = true;
    [data enumerateByteRangesUsingBlock:^(const void* bytes, NSRange range, BOOL* stop) {
        fine = self.wanted->data(static_cast<const char*>(bytes), static_cast<std::size_t>(range.length));
        *stop = !fine;
    }];
    if (!fine) {
        self.good = NO;
        [task cancel];
    }
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (error != nil) {
        self.good = NO;
    }
    dispatch_semaphore_signal(self.over);
}

@end

// ---------------------------------------------------------------- The game server

namespace {

// Everything that happens in a match is short binary messages. They start with a number below 32, text starts with "{".
bool isBinary(const std::string& message) { return !message.empty() && static_cast<unsigned char>(message[0]) < 32; }

constexpr NSTimeInterval kPingSeconds = 3.0;
constexpr NSTimeInterval kSilence = 20.0;  // the server answers every ping, so silence is a dead line

}  // namespace

@interface TTSocket : NSObject <NSURLSessionWebSocketDelegate> {
@public
    std::mutex lock;  // of messages
    std::vector<std::string> messages;
    std::atomic<int> state;
    std::atomic<int> ping;
    std::atomic<int> waiting;  // messages that are not sent yet
}
@property(nonatomic, copy) NSString* host;
@property(nonatomic, strong) dispatch_queue_t queue;  // everything below runs only here
@property(nonatomic, strong) NSOperationQueue* line;
@property(nonatomic, strong) NSURLSession* session;
@property(nonatomic, strong) NSURLSessionWebSocketTask* task;
@property(nonatomic, strong) dispatch_source_t timer;
@property(nonatomic) BOOL wanted;
@property(nonatomic) BOOL opened;
@property(nonatomic) int failed;
@property(nonatomic) int turn;  // counts the tries, so that a late answer of an old one does nothing
@property(nonatomic) NSTimeInterval began;
@property(nonatomic) NSTimeInterval pingAt;
@property(nonatomic) NSTimeInterval heardAt;
@end

@implementation TTSocket

- (instancetype)initWithHost:(NSString*)host {
    self = [super init];
    if (self != nil) {
        state.store(host.length > 0 ? 1 : 0);
        ping.store(0);
        waiting.store(0);
        _host = [host copy];
        _queue = dispatch_queue_create("com.totoyo.online", DISPATCH_QUEUE_SERIAL);
        _line = [[NSOperationQueue alloc] init];
        _line.maxConcurrentOperationCount = 1;
        _line.underlyingQueue = _queue;
        NSURLSessionConfiguration* settings = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        settings.timeoutIntervalForRequest = 20.0;
        settings.networkServiceType = NSURLNetworkServiceTypeResponsiveData;
        _session = [NSURLSession sessionWithConfiguration:settings delegate:self delegateQueue:_line];
    }
    return self;
}

- (NSTimeInterval)now {
    return [NSProcessInfo processInfo].systemUptime;
}

- (void)start {
    dispatch_async(self.queue, ^{
        if (self.wanted || self.host.length == 0) {
            return;
        }
        self.wanted = YES;
        self.failed = 0;
        [self connect];
    });
}

- (void)stop {
    dispatch_async(self.queue, ^{
        self.wanted = NO;
        [self drop];
        self->state.store(1);
    });
}

- (void)connect {
    if (!self.wanted || self.task != nil) {
        return;
    }
    ++self.turn;
    self.opened = NO;
    self.began = [self now];
    NSURL* url = [NSURL URLWithString:[NSString stringWithFormat:@"wss://%@/ws", self.host]];
    if (url == nil) {
        return;
    }
    self.task = [self.session webSocketTaskWithURL:url];
    self.task.maximumMessageSize = 1 << 20;
    [self.task resume];
    const int turn = self.turn;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(10 * NSEC_PER_SEC)), self.queue, ^{
        if (turn == self.turn && !self.opened) {
            [self lost];
        }
    });
}

- (void)drop {
    ++self.turn;
    self.opened = NO;
    if (self.timer != nil) {
        dispatch_source_cancel(self.timer);
        self.timer = nil;
    }
    [self.task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeGoingAway reason:nil];
    self.task = nil;
    waiting.store(0);
    ping.store(0);
}

- (void)lost {
    if (self.task == nil) {
        return;
    }
    // A connection that worked for a while may come back at once. Others wait longer each time.
    self.failed = [self now] - self.began > 30.0 ? 0 : self.failed + 1;
    [self drop];
    state.store(1);
    const double pause = std::min(15.0, 0.7 * static_cast<double>(1 << std::min(self.failed, 5))) + arc4random_uniform(600) / 1000.0;
    const int turn = self.turn;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(pause * NSEC_PER_SEC)), self.queue, ^{
        if (turn == self.turn) {
            [self connect];
        }
    });
}

- (void)listen {
    const int turn = self.turn;
    [self.task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage* message, NSError* error) {
        // iOS may call this on another thread.
        dispatch_async(self.queue, ^{
            if (turn != self.turn) {
                return;
            }
            if (error != nil || message == nil) {
                [self lost];
                return;
            }
            self.heardAt = [self now];
            [self take:message];
            [self listen];
        });
    }];
}

- (void)take:(NSURLSessionWebSocketMessage*)message {
    std::string text;
    if (message.type == NSURLSessionWebSocketMessageTypeData) {
        text.assign(static_cast<const char*>(message.data.bytes), message.data.length);
    } else {
        NSData* bytes = [message.string dataUsingEncoding:NSUTF8StringEncoding];
        text.assign(static_cast<const char*>(bytes.bytes), bytes.length);
        if (text.size() < 40 && text.rfind("{\"t\":\"pong\"", 0) == 0) {
            const int now = std::clamp(static_cast<int>(([self now] - self.pingAt) * 1000.0), 1, 9999);
            // Softer, so that the number does not jump.
            const int before = ping.load();
            ping.store(before == 0 ? now : (before * 2 + now) / 3);
            return;
        }
    }
    const std::lock_guard<std::mutex> guard(lock);
    // While the game does not run nobody reads them.
    if (messages.size() < 2000) {
        messages.push_back(std::move(text));
    }
}

- (void)write:(const std::string&)message {
    NSURLSessionWebSocketMessage* packed = nil;
    if (isBinary(message)) {
        packed = [[NSURLSessionWebSocketMessage alloc] initWithData:[NSData dataWithBytes:message.data() length:message.size()]];
    } else {
        NSString* text = [[NSString alloc] initWithBytes:message.data() length:message.size() encoding:NSUTF8StringEncoding];
        if (text == nil) {
            return;
        }
        packed = [[NSURLSessionWebSocketMessage alloc] initWithString:text];
    }
    const int turn = self.turn;
    waiting.fetch_add(1);
    [self.task sendMessage:packed
         completionHandler:^(NSError* error) {
             dispatch_async(self.queue, ^{
                 if (turn != self.turn) {
                     return;
                 }
                 self->waiting.fetch_sub(1);
                 if (error != nil) {
                     [self lost];
                 }
             });
         }];
}

- (void)beat {
    if ([self now] - self.heardAt > kSilence) {
        [self lost];
        return;
    }
    self.pingAt = [self now];
    [self write:"{\"t\":\"ping\",\"n\":0,\"ms\":" + std::to_string(ping.load()) + "}"];
}

- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didOpenWithProtocol:(NSString*)protocol {
    if (task != self.task) {
        return;
    }
    self.opened = YES;
    self.heardAt = [self now];
    state.store(2);
    [self listen];
    self.timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, self.queue);
    dispatch_source_set_timer(self.timer, dispatch_time(DISPATCH_TIME_NOW, 0), static_cast<uint64_t>(kPingSeconds * NSEC_PER_SEC), NSEC_PER_SEC / 20);
    __weak TTSocket* weak = self;
    dispatch_source_set_event_handler(self.timer, ^{
        [weak beat];
    });
    dispatch_resume(self.timer);
}

- (void)URLSession:(NSURLSession*)session
       webSocketTask:(NSURLSessionWebSocketTask*)task
    didCloseWithCode:(NSURLSessionWebSocketCloseCode)code
              reason:(NSData*)reason {
    if (task == self.task) {
        [self lost];
    }
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (task == self.task) {
        LOG_INFO("Online: %s", error != nil ? error.localizedDescription.UTF8String : "closed");
        [self lost];
    }
}

@end

namespace totoyo {

WebGet iosWebGet() {
    return [](const WebRequest& request, const std::atomic<bool>& stop) {
        @autoreleasepool {
            NSURL* url = [NSURL URLWithString:[NSString stringWithUTF8String:request.url.c_str()]];
            if (url == nil) {
                return false;
            }
            NSMutableURLRequest* question = [NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:15.0];
            [question setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];
            if (request.from > 0) {
                [question setValue:[NSString stringWithFormat:@"bytes=%lld-", static_cast<long long>(request.from)] forHTTPHeaderField:@"Range"];
            }
            TTDownload* download = [[TTDownload alloc] init];
            download.wanted = &request;
            download.over = dispatch_semaphore_create(0);
            NSURLSessionConfiguration* settings = [NSURLSessionConfiguration ephemeralSessionConfiguration];
            NSURLSession* session = [NSURLSession sessionWithConfiguration:settings delegate:download delegateQueue:nil];
            NSURLSessionDataTask* task = [session dataTaskWithRequest:question];
            [task resume];
            bool cancelled = false;
            // request lives only as long as this function, so it always waits for the end.
            while (dispatch_semaphore_wait(download.over, dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(NSEC_PER_SEC / 10))) != 0) {
                if (stop && !cancelled) {
                    cancelled = true;
                    [task cancel];
                }
            }
            [session finishTasksAndInvalidate];
            return download.good && !cancelled;
        }
    };
}

struct IosSocket::Impl {
    TTSocket* socket;
};

IosSocket::IosSocket(const std::string& host) : impl_(std::make_unique<Impl>()) {
    impl_->socket = [[TTSocket alloc] initWithHost:[NSString stringWithUTF8String:host.c_str()]];
}

IosSocket::~IosSocket() { stop(); }

void IosSocket::start() { [impl_->socket start]; }

void IosSocket::stop() { [impl_->socket stop]; }

bool IosSocket::send(const std::string& message) {
    TTSocket* socket = impl_->socket;
    if (socket->state.load() != 2 || socket->waiting.load() > 200) {
        return false;
    }
    const std::string copy = message;
    dispatch_async(socket.queue, ^{
        if (socket.opened) {
            [socket write:copy];
        }
    });
    return true;
}

std::vector<std::string> IosSocket::take() {
    const std::lock_guard<std::mutex> guard(impl_->socket->lock);
    return std::exchange(impl_->socket->messages, {});
}

NetStatus IosSocket::status() const {
    return {static_cast<NetStatus::State>(impl_->socket->state.load()), impl_->socket->ping.load()};
}

struct IosPath::Impl {
    nw_path_monitor_t monitor;
    std::shared_ptr<std::atomic<bool>> costs = std::make_shared<std::atomic<bool>>(false);
};

IosPath::IosPath() : impl_(std::make_unique<Impl>()) {
    impl_->monitor = nw_path_monitor_create();
    const std::shared_ptr<std::atomic<bool>> costs = impl_->costs;
    nw_path_monitor_set_queue(impl_->monitor, dispatch_queue_create("com.totoyo.path", DISPATCH_QUEUE_SERIAL));
    nw_path_monitor_set_update_handler(impl_->monitor, ^(nw_path_t path) {
        costs->store(nw_path_is_expensive(path) || nw_path_is_constrained(path));
    });
    nw_path_monitor_start(impl_->monitor);
}

IosPath::~IosPath() { nw_path_monitor_cancel(impl_->monitor); }

bool IosPath::costsMoney() const { return impl_->costs->load(); }

}  // namespace totoyo
