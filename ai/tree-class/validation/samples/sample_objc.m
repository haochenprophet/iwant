#import <Foundation/Foundation.h>

@interface Greeter : NSObject
@property (nonatomic, strong) NSString *name;
- (instancetype)initWithName:(NSString *)name;
- (NSInteger)add:(NSInteger)a to:(NSInteger)b;
@end

@implementation Greeter
- (instancetype)initWithName:(NSString *)name {
    self = [super init];
    if (self) { _name = name; }
    return self;
}
- (NSInteger)add:(NSInteger)a to:(NSInteger)b {
    return a + b;
}
@end
