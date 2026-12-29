// Local, versioned history. Only the game thread reads or publishes entries.
#import <Foundation/Foundation.h>
#import <CommonCrypto/CommonDigest.h>
static NSData *historyDigest(NSData *bytes) {
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(bytes.bytes,(CC_LONG)bytes.length,digest);
    return [NSData dataWithBytes:digest length:sizeof digest];
}
static NSDictionary *historyRead(NSString *path, NSString *format) {
    NSDictionary *entry = [NSDictionary dictionaryWithContentsOfFile:path];
    NSData *data = entry[@"payload"];
    if (![data isKindOfClass:NSData.class] || !data.length || data.length>UINT32_MAX ||
        ![format isEqual:entry[@"format"]] || ![entry[@"date"] isKindOfClass:NSDate.class] ||
        ![entry[@"label"] isKindOfClass:NSString.class] ||
        ![historyDigest(data) isEqual:entry[@"digest"]]) return nil;
    return entry;
}
static NSArray *historyPaths(NSString *folder, NSString *format) {
    NSMutableArray *paths = [NSMutableArray array];
    for (NSString *file in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:folder error:NULL]) {
        NSString *path = [folder stringByAppendingPathComponent:file];
        if ([file hasSuffix:@".wstate"] && historyRead(path,format)) [paths addObject:path];
    }
    return [paths sortedArrayUsingSelector:@selector(compare:)];
}
static BOOL historyWrite(NSString *folder, NSString *format, NSString *label, NSData *payload) {
    if (!payload.length || payload.length>UINT32_MAX) return NO;
    NSFileManager *fm = NSFileManager.defaultManager;
    if (![fm createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:NULL]) return NO;
    NSArray *old = historyPaths(folder,format);
    long long serial = [[old.lastObject lastPathComponent] longLongValue]+1;
    NSString *name = [NSString stringWithFormat:@"%018lld-%@.wstate",serial,NSUUID.UUID.UUIDString];
    NSString *path = [folder stringByAppendingPathComponent:name];
    NSDictionary *entry = @{@"payload":payload,@"date":[NSDate date],@"format":format,
                            @"digest":historyDigest(payload),@"label":label};
    NSData *encoded = [NSPropertyListSerialization dataWithPropertyList:entry format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
    if (![encoded writeToFile:path options:NSDataWritingAtomic error:NULL] || !historyRead(path,format)) return NO;
    for (NSUInteger i=0;i+10<=old.count;i++) [fm removeItemAtPath:old[i] error:NULL];
    return YES;
}
