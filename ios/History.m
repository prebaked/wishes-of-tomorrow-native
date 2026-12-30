#import "History.h"
#include "WishesTrace.h"
#import <TargetConditionals.h>
static NSString *const format=@"wishes-arm64-layout1-14-v1";
static NSString *folder;
static NSData *pending;
static NSArray<NSDictionary *> *menuEntries;
static NSString *label;
static unsigned nextCapture, nextStore;
extern unsigned frame_count(void);
static const unsigned chip=131072;

unsigned wishes_capture_due(void) {
    return folder && (int)(frame_count()-nextCapture)>=0;
}
void wishes_flush_history(void) {
    @autoreleasepool {
        if (!pending) return;
        if (historyWrite(folder,format,label,pending)) {
            fprintf(stderr,"History saved %s\n",label.UTF8String);
            wishes_trace("checkpoint committed f=%u",frame_count());
            pending=nil;
        } else { wishes_trace("checkpoint write failed"); fprintf(stderr,"History write failed\n"); }
    }
}
void wishes_publish(const void *image,int group,int map,int x,int y) {
    @autoreleasepool {
        unsigned frame=frame_count();
        nextCapture=frame+12;
        pending=[NSData dataWithBytes:image length:chip];
        label=[NSString stringWithFormat:@"Map %d.%d   ·   %d, %d",group,map,x,y];
        if ((int)(frame-nextStore)>=0) {
            nextStore=frame+3600;
            wishes_flush_history();
        }
    }
}
// The game owns the title screen and checkpoint selection. Keep an immutable
// snapshot for the duration of the menu so a highlighted row cannot move.
int wishes_history_refresh(void) {
    @autoreleasepool {
        NSMutableArray *entries = [NSMutableArray array];
        if (folder) {
            for (NSString *path in historyPaths(folder,format).reverseObjectEnumerator) {
                NSDictionary *entry = historyRead(path,format);
                if ([entry[@"payload"] length] == chip) [entries addObject:entry];
                if (entries.count == 10) break;
            }
        }
        menuEntries = [entries copy];
        wishes_trace("valid checkpoints=%lu",(unsigned long)menuEntries.count);
        return (int)menuEntries.count;
    }
}

const void *wishes_history_entry(unsigned index, int *components) {
    @autoreleasepool {
        if (index >= menuEntries.count) return NULL;
        NSDictionary *entry = menuEntries[index];
        if (components) {
            NSCalendar *cal = [[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian];
            cal.timeZone = NSTimeZone.localTimeZone;
            NSDateComponents *date = [cal components:NSCalendarUnitMonth | NSCalendarUnitDay |
                                     NSCalendarUnitHour | NSCalendarUnitMinute | NSCalendarUnitSecond fromDate:entry[@"date"]];
            components[0] = (int)date.month;
            components[1] = (int)date.day;
            components[2] = (int)date.hour;
            components[3] = (int)date.minute;
            components[4] = (int)date.second;
        }
        return [entry[@"payload"] bytes];
    }
}

void wishes_history_close(void) {
    menuEntries = nil;
}

#if TARGET_OS_IOS
void wishes_history_init(void) {
    NSArray *args = NSProcessInfo.processInfo.arguments;
    if ([args containsObject:@"battlecheck"] || [args containsObject:@"refreshcheck"]) {
        folder = [NSHomeDirectory() stringByAppendingPathComponent:@"tmp/WishesQA9/History"];
    } else if ([args containsObject:@"historycheck"] || [args containsObject:@"historyload"]) {
        folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/HistoryQA2/History"];
    } else {
        if ([args containsObject:@"savecheck"] || [args containsObject:@"loadcheck"] || [args containsObject:@"rotationcheck"] ||
            [args containsObject:@"padcheck"] || [args containsObject:@"chordcheck"]) return;
        folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/History"];
    }
    wishes_trace("game title startup");
}
#else
__attribute__((constructor)) static void hostHistory(void) {
    folder = @"Test/History";
}
#endif
