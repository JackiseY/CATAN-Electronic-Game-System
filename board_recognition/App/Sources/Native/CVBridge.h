#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
@interface CVBridge : NSObject
+ (nullable NSDictionary<NSString *, NSData *> *)recognizeImage:(NSData *)imageData
    reference:(nullable NSData *)referenceData
    corners:(NSArray<NSArray<NSNumber *> *> *)corners
    resources:(NSURL *)resourcesURL
    error:(NSError * _Nullable * _Nullable)error NS_SWIFT_NAME(recognize(image:reference:corners:resources:));
+ (nullable NSDictionary<NSString *, NSData *> *)calibrateImage:(NSData *)imageData
    corners:(NSArray<NSArray<NSNumber *> *> *)corners
    rotation:(NSInteger)rotation
    resources:(NSURL *)resourcesURL
    error:(NSError * _Nullable * _Nullable)error NS_SWIFT_NAME(calibrate(image:corners:rotation:resources:));
@end
NS_ASSUME_NONNULL_END
