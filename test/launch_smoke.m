#import <UIKit/UIKit.h>
#include <stdio.h>

@interface LC32LaunchSmokeDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, retain) UIWindow *window;
@end

@implementation LC32LaunchSmokeDelegate
- (BOOL)application:(UIApplication *)application
        didFinishLaunchingWithOptions:(NSDictionary *)options {
    (void)application;
    (void)options;
    UIWindow *window = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
    UIViewController *controller = [[UIViewController alloc] init];
    UILabel *label = [[UILabel alloc] initWithFrame:controller.view.bounds];
    label.text = @"ARM32 guest running";
    label.textColor = [UIColor whiteColor];
    label.textAlignment = NSTextAlignmentCenter;
    label.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    controller.view.backgroundColor = [UIColor blackColor];
    [controller.view addSubview:label];
    [label release];
    window.rootViewController = controller;
    [controller release];
    self.window = window;
    [window release];
    [self.window makeKeyAndVisible];
    puts("lc32-launch-smoke: reached guest UIApplication delegate");
    return YES;
}

- (void)dealloc {
    [_window release];
    [super dealloc];
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil,
            NSStringFromClass([LC32LaunchSmokeDelegate class]));
    }
}
