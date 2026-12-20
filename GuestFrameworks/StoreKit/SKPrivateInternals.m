#import <StoreKit/StoreKit.h>
#import <LC32/LC32.h>

/*
 * Private StoreKit 18+ state that SatellaJailed and similar IAP tweaks read
 * through key-value coding.  The captured iOS 10 encodings are authoritative
 * for the guest ABI; these classes only describe the private ivars that KVC
 * resolves by name.  StoreKit is built with ARC, so the strong ivars are
 * released by compiler-generated destruction.
 */

@interface SKProductsResponseInternal : NSObject {
@public
    id _invalidIdentifiers;
    id _products;
}
@end

@implementation SKProductsResponseInternal
@end

@interface SKProductsRequestInternal : NSObject {
@public
    id _productIdentifiers;
}
@end

@implementation SKProductsRequestInternal
@end
