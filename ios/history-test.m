#import "History.h"
#include <assert.h>
int main(void) { @autoreleasepool {
 NSString *dir=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
 for (int i=0;i<13;i++) assert(historyWrite(dir,@"v1",@"slot",[NSData dataWithBytes:&i length:sizeof i]));
 NSArray *files=historyPaths(dir,@"v1");
 assert(files.count==10 && historyPaths(dir,@"v2").count==0);
 assert(*(const int *)[historyRead(files.firstObject,@"v1")[@"payload"] bytes]==3);
 NSMutableDictionary *bad=[NSMutableDictionary dictionaryWithContentsOfFile:files.lastObject];
 bad[@"payload"]=[@"broken" dataUsingEncoding:NSUTF8StringEncoding];
 assert([bad writeToFile:files.lastObject atomically:YES]);
 assert(historyPaths(dir,@"v1").count==9);
 assert(!historyWrite(files.firstObject,@"v1",@"blocked",bad[@"payload"]));
 assert(historyPaths(dir,@"v1").count==9);
 assert([NSFileManager.defaultManager removeItemAtPath:dir error:NULL]);
 puts("PASS rotation, rollback, incompatible format, corrupted payload, failed write");
} }
