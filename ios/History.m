#import "History.h"
#include "WishesTrace.h"
#import <TargetConditionals.h>
static NSString *const format=@"wishes-arm64-layout1-14-v1";
static NSString *folder;
static NSData *pending, *selected;
static NSString *label;
static unsigned nextCapture, nextStore;
extern unsigned frame_count(void);
static const unsigned chip=131072;

void wishes_restore_image(void *image) {
    if (selected.length==chip) {
        memcpy(image,selected.bytes,chip);
        wishes_trace("checkpoint restored in memory");
        fprintf(stderr,"History restored in memory\n");
        selected=nil;
    }
}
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
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#import <GameController/GameController.h>
@interface HistoryMenu : UITableViewController
@property(nonatomic,strong) NSArray *paths;
@property(nonatomic,strong) NSTimer *poll;
@property(nonatomic) NSInteger cursor;
@property(nonatomic) BOOL held;
@property(nonatomic,copy) void (^start)(void);
@end
@implementation HistoryMenu
- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)section { return self.paths.count+1; }
- (NSString *)tableView:(UITableView *)tv titleForHeaderInSection:(NSInteger)section { return @"Wishes   /   Load a checkpoint, then choose Continue"; }
- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)idx {
    UITableViewCell *cell=[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil];
    if (!idx.row) {
        cell.textLabel.text=@"Start normally";
        cell.detailTextLabel.text=@"Use your manual save or start a new game";
    } else {
        NSDictionary *item=historyRead(self.paths[idx.row-1],format);
        cell.textLabel.text=[NSDateFormatter localizedStringFromDate:item[@"date"] dateStyle:NSDateFormatterMediumStyle timeStyle:NSDateFormatterMediumStyle];
        cell.detailTextLabel.text=item[@"label"];
    }
    return cell;
}
- (void)choose:(NSInteger)row {
    if (!self.start) return;
    if (row) {
        selected=historyRead(self.paths[row-1],format)[@"payload"];
        if (selected.length!=chip) { selected=nil; return; }
    }
    wishes_trace("start selection row=%ld",(long)row);
    [self.poll invalidate];
    void (^start)(void)=self.start;
    self.start=nil;
    start();
}
- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)index { [self choose:index.row]; }
- (void)tick:(NSTimer *)timer {
    GCExtendedGamepad *pad=GCController.controllers.firstObject.extendedGamepad;
    float y=pad.dpad.yAxis.value+pad.leftThumbstick.yAxis.value;
    BOOL down=fabsf(y)>.5 || pad.buttonA.pressed || pad.buttonB.pressed;
    if (down && !self.held) {
        if (pad.buttonA.pressed || pad.buttonB.pressed) { [self choose:pad.buttonB.pressed ? 0:self.cursor]; return; }
        self.cursor=MAX(0,MIN((NSInteger)self.paths.count,self.cursor+(y>0?-1:1)));
        [self.tableView selectRowAtIndexPath:[NSIndexPath indexPathForRow:self.cursor inSection:0] animated:NO scrollPosition:UITableViewScrollPositionMiddle];
    }
    self.held=down;
}
@end
void wishes_choose(UIWindow *window,void (^start)(void)) {
    NSArray *args=NSProcessInfo.processInfo.arguments;
    BOOL test=[args containsObject:@"historycheck"] || [args containsObject:@"historyload"];
    if (!test && ([args containsObject:@"battlecheck"] || [args containsObject:@"savecheck"] || [args containsObject:@"loadcheck"] ||
        [args containsObject:@"rotationcheck"] || [args containsObject:@"padcheck"] || [args containsObject:@"chordcheck"])) { start(); return; }
    folder=[NSHomeDirectory() stringByAppendingPathComponent:test ? @"Documents/HistoryQA2/History" : @"Documents/History"];
    if ([args containsObject:@"historycheck"]) { start(); return; }
    NSArray *paths=historyPaths(folder,format);
    wishes_trace("valid checkpoints=%lu",(unsigned long)paths.count);
    if (!paths.count) { start(); return; }
    HistoryMenu *menu=[[HistoryMenu alloc] initWithStyle:UITableViewStyleInsetGrouped];
    menu.paths=paths.reverseObjectEnumerator.allObjects;
    menu.start=^{
        window.rootViewController=[UIViewController new];
        dispatch_async(dispatch_get_main_queue(),start);
    };
    window.rootViewController=menu;
    [menu.tableView selectRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0] animated:NO scrollPosition:UITableViewScrollPositionTop];
    if ([args containsObject:@"historyload"]) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{
            UITableViewCell *cell=[menu.tableView cellForRowAtIndexPath:[NSIndexPath indexPathForRow:1 inSection:0]];
            if (cell.textLabel.text.length && menu.paths.count>=2) [menu choose:menu.paths.count];
        });
    }
    menu.poll=[NSTimer scheduledTimerWithTimeInterval:.035 target:menu selector:@selector(tick:) userInfo:nil repeats:YES];
}
#else
__attribute__((constructor)) static void hostHistory(void) {
    @autoreleasepool {
        folder=@"Test/History";
        if (getenv("RESTORE")) {
            NSArray *files=historyPaths(folder,format);
            selected=historyRead(files.firstObject,format)[@"payload"];
        }
    }
}
#endif
