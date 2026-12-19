#import <Foundation/Foundation.h>

#include <stdio.h>

static unsigned checks, failures;
static void check(const char *name, BOOL passed) {
    ++checks;
    failures += !passed;
    printf("foundation-exception-%s: %s\n", name, passed ? "PASS" : "FAIL");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [NSAutoreleasePool new];

    /* Native collections raise NSRangeException themselves. The bridge must
     * deliver that host exception to this runtime instead of letting it
     * unwind through the emulator's native frames. */
    BOOL caughtRange = NO;
    BOOL finallyRan = NO;
    @try {
        NSArray *empty = [NSArray array];
        (void)[empty objectAtIndex:0];
        printf("foundation-exception: objectAtIndex: returned\n");
    } @catch(NSException *exception) {
        caughtRange =
            [[exception name] isEqualToString:NSRangeException] &&
            [[exception reason] rangeOfString:@"index 0 beyond bounds"].location
                != NSNotFound;
        printf("foundation-exception-caught: %s\n",
            [[exception reason] UTF8String] ?: "(null)");
    } @finally {
        finallyRan = YES;
    }
    check("empty-array-range", caughtRange && finallyRan);

    /* A caught host exception must also survive a rethrow and keep its
     * identity when it crosses nested @try blocks. */
    NSMutableArray *emptyMutable = [[NSMutableArray alloc] init];
    BOOL rethrown = NO;
    @try {
        @try {
            (void)[emptyMutable objectAtIndex:0];
        } @catch(NSException *exception) {
            @throw;
        }
    } @catch(NSException *exception) {
        rethrown = [[exception name] isEqualToString:NSRangeException];
    }
    [emptyMutable release];
    check("nested-rethrow", rethrown);

    /* NSException's own raise forwards to the host class as well. */
    BOOL raised = NO;
    @try {
        [NSException raise:NSInvalidArgumentException format:@"guest %d", 7];
    } @catch(NSException *exception) {
        raised =
            [[exception name] isEqualToString:NSInvalidArgumentException] &&
            [[exception reason] isEqualToString:@"guest 7"];
    }
    check("explicit-raise", raised);

    /* Handling an exception must leave later host calls unaffected. */
    NSArray *values = [NSArray arrayWithObjects:@"first", @"second", nil];
    check("later-calls", values.count == 2 &&
        [[values objectAtIndex:1] isEqualToString:@"second"]);

    [pool drain];
    printf("foundation-exception: %s (%u checks)\n",
        failures ? "FAIL" : "PASS", checks);
    return failures != 0;
}
