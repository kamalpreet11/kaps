#import <Foundation/Foundation.h>

#import "KapsServices.h"

#include "chat_queue.h"

/* The chat core service: owns the conversation with the agent, sends one turn
 * at a time in the background and keeps it all in its state folder. The rules
 * are in lib/kaps/chat_queue.c. Views show `chat` and listen for
 * KapsServiceDidChangeNotification. */
@interface KapsChatService : NSObject <KapsService> {
  NSString *stateFile;
  kaps_chat *chat;
  BOOL running;
  BOOL requesting;
  NSUInteger generation; /* bumped to drop the reply to an abandoned request */
  NSTimer *timer;
  NSString *problem;
}

/* Valid until the next change notification. */
@property (nonatomic, readonly) const kaps_chat *chat;
@property (nonatomic, readonly) BOOL configured; /* kaps.conf has the agent's four lines */
@property (nonatomic, readonly) BOOL thinking;   /* a turn is out */
@property (nonatomic, readonly) NSString *problem; /* why the last turn didn't work, or nil */

/* NO when the text is blank or too long, or too many messages are waiting. */
- (BOOL)send:(NSString *)text;
- (void)retry;
/* Clears the page and starts a new conversation. What the agent remembers stays. */
- (void)newChat;
- (void)saveDraft:(NSString *)draft;

@end
