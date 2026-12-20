#import <StoreKit/StoreKit.h>
#import <LC32/LC32.h>

/*
 * Private StoreKit 18+ state that SatellaJailed and similar IAP tweaks read
 * through key-value coding.  The captured iOS 10 encodings are authoritative
 * for the guest ABI; these classes only describe the private ivars that KVC
 * resolves by name.
 */

@interface SKProductsResponseInternal : NSObject {
@public
    id _invalidIdentifiers;
    id _products;
}
@end

@implementation SKProductsResponseInternal

- (void).cxx_destruct {
    objc_storeStrong((id *)&_products, 0);
    objc_storeStrong((id *)&_invalidIdentifiers, 0);
}

@end

@interface SKProductsRequestInternal : NSObject {
@public
    id _productIdentifiers;
}
@end

@implementation SKProductsRequestInternal

- (void).cxx_destruct {
    objc_storeStrong((id *)&_productIdentifiers, 0);
}

@end
