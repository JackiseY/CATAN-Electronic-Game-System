#import "CVBridge.h"
#include "CVCore.hpp"
#include <chrono>
#include <set>

// Validate JSON containers before subscripting: malformed resources must become
// Swift errors, not Objective-C range/selector exceptions that terminate the app.
static NSDictionary *dictionary(id value) {
    if (![value isKindOfClass:[NSDictionary class]]) throw std::runtime_error("Invalid CV resource dictionary.");
    return value;
}
static NSArray *array(id value) {
    if (![value isKindOfClass:[NSArray class]]) throw std::runtime_error("Invalid CV resource array.");
    return value;
}
static NSArray *numericVector(id value, NSUInteger count) {
    NSArray *values = array(value);
    if (values.count != count) throw std::runtime_error("Invalid CV numeric vector length.");
    for (id number in values) {
        if (![number isKindOfClass:[NSNumber class]] || !std::isfinite([number doubleValue]))
            throw std::runtime_error("Invalid CV numeric value.");
    }
    return values;
}
// Decode an encoded image after checking that a nonempty buffer is available.
static cv::Mat decode(NSData *data) {
    if (!data || !data.length || data.length > 64 * 1024 * 1024)
        throw std::runtime_error("Unsupported image size or empty image data.");
    const auto *start = static_cast<const uchar *>(data.bytes);
    std::vector<uchar> bytes(start, start + data.length);
    cv::Mat bgr = cv::imdecode(bytes, cv::IMREAD_COLOR);
    if (bgr.empty()) throw std::runtime_error("Unsupported or damaged image.");
    return bgr;
}
// Encode diagnostics for the Swift review screens.
static NSData *png(const cv::Mat &mat) {
    std::vector<uchar> bytes;
    if (!cv::imencode(".png", mat, bytes)) throw std::runtime_error("Could not encode the CV preview.");
    return [NSData dataWithBytes:bytes.data() length:bytes.size()];
}
@implementation CVBridge
// Load validated prototypes, run local CV, and serialize predictions and previews.
+ (NSDictionary<NSString *, NSData *> *)recognizeImage:(NSData *)imageData reference:(NSData *)referenceData
    corners:(NSArray<NSArray<NSNumber *> *> *)corners resources:(NSURL *)resourcesURL error:(NSError **)error {
    // NSError out-parameters are autoreleasing. Keep strong owners outside the
    // inner pool, then hand them to Swift only after that pool has drained.
    NSError *failure = nil;
    NSDictionary<NSString *, NSData *> *output = nil;
    @autoreleasepool {
        try {
            NSURL *profilesURL = [resourcesURL URLByAppendingPathComponent:@"terrain_profiles.json"];
            NSData *profileData = [NSData dataWithContentsOfURL:profilesURL];
            NSDictionary *config = profileData ? [NSJSONSerialization JSONObjectWithData:profileData options:0 error:nil] : nil;
            config = dictionary(config);
            std::vector<boardcv::Profile> profiles;
            NSDictionary *entries = dictionary(config[@"profiles"]);
            NSDictionary *appearance = dictionary(config[@"appearance_profiles"]);
            NSSet *expected = [NSSet setWithArray:@[@"forest", @"hills", @"pasture", @"fields", @"mountains", @"desert"]];
            if (![[NSSet setWithArray:entries.allKeys] isEqualToSet:expected] ||
                ![[NSSet setWithArray:appearance.allKeys] isEqualToSet:expected])
                throw std::runtime_error("CV profiles must contain all six terrain types.");
            for (NSString *name in [[entries allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
                boardcv::Profile p; p.name = name.UTF8String;
                for (id raw in array(entries[name])) {
                    NSArray *v = numericVector(raw, 3);
                    p.hsv.emplace_back([v[0] doubleValue], [v[1] doubleValue], [v[2] doubleValue]);
                }
                for (id raw in array(appearance[name])) {
                    NSArray *v = numericVector(raw, 5);
                    p.appearance.emplace_back([v[0] doubleValue], [v[1] doubleValue], [v[2] doubleValue], [v[3] doubleValue], [v[4] doubleValue]);
                }
                profiles.push_back(p);
            }
            NSArray *s = numericVector(config[@"distance_scales"], 3);
            cv::Vec3d scales([s[0] doubleValue], [s[1] doubleValue], [s[2] doubleValue]);
            NSURL *templateURL = [resourcesURL URLByAppendingPathComponent:@"Templates"];
            NSData *manifestData = [NSData dataWithContentsOfURL:[templateURL URLByAppendingPathComponent:@"manifest.json"]];
            NSArray *manifest = manifestData ? [NSJSONSerialization JSONObjectWithData:manifestData options:0 error:nil] : nil;
            std::vector<boardcv::GlyphTemplate> templates;
            manifest = array(manifest);
            if (!manifest.count || manifest.count > 1000) throw std::runtime_error("Invalid number template count.");
            const std::set<int> allowed = {2,3,4,5,6,8,9,10,11,12};
            std::set<int> represented;
            for (id raw in manifest) {
                NSDictionary *item = dictionary(raw);
                id filename = item[@"file"], number = item[@"number"];
                if (![filename isKindOfClass:[NSString class]] || ![filename length] ||
                    ![filename isEqualToString:[filename lastPathComponent]] ||
                    ![[filename pathExtension] isEqualToString:@"png"] ||
                    ![number isKindOfClass:[NSNumber class]] || !allowed.count([number intValue]) ||
                    [number doubleValue] != [number intValue])
                    throw std::runtime_error("Invalid number template entry.");
                represented.insert([number intValue]);
                std::string path = [templateURL URLByAppendingPathComponent:item[@"file"]].path.UTF8String;
                cv::Mat glyph = cv::imread(path, cv::IMREAD_GRAYSCALE);
                if (glyph.size() != cv::Size(64,64)) throw std::runtime_error("A number template is missing or invalid.");
                templates.push_back({[item[@"number"] intValue], glyph});
            }
            if (represented != allowed) throw std::runtime_error("Number templates do not cover all allowed tokens.");
            std::vector<cv::Point2f> manual;
            cv::Mat image = decode(imageData), reference;
            if (referenceData) reference = decode(referenceData);
            for (id raw in array(corners)) {
                NSArray *point = numericVector(raw, 2);
                double x = [point[0] doubleValue], y = [point[1] doubleValue];
                if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || x > 1 || y < 0 || y > 1)
                    throw std::runtime_error("Manual corners must be inside the image.");
                manual.emplace_back(x * image.cols, y * image.rows);
            }
            auto start = std::chrono::steady_clock::now();
            std::string framePath = [resourcesURL URLByAppendingPathComponent:@"reference_board.jpeg"].path.UTF8String;
            cv::Mat frameReference = cv::imread(framePath, cv::IMREAD_COLOR);
            auto result = boardcv::recognize(image, reference, manual, profiles, scales, templates, frameReference);
            NSMutableArray *tiles = [NSMutableArray array];
            for (auto &t : result.tiles) {
                [tiles addObject:@{@"tile_id":@(t.id.c_str()), @"row":@(t.row), @"col":@(t.col),
                    @"terrain":t.terrain.empty() ? (id)[NSNull null] : @(t.terrain.c_str()),
                    @"number":t.number ? (id)@(t.number) : [NSNull null], @"candidate_number":t.candidate ? (id)@(t.candidate) : [NSNull null],
                    @"number_status":@(t.numberStatus.c_str()), @"terrain_score":@(t.terrainScore),
                    @"number_score":@(t.numberScore), @"observed_pip_components":@(t.pipCount), @"number_margin":@(t.margin),
                    @"possible_occlusion":@(t.occlusion), @"token_detected":@(t.token),
                    @"hsv":@[@(t.hsv[0]),@(t.hsv[1]),@(t.hsv[2])], @"appearance":@[@(t.appearance[0]),@(t.appearance[1]),@(t.appearance[2]),@(t.appearance[3]),@(t.appearance[4])],@"sampled_pixels":@(t.sampledPixels)}];
            }
            NSMutableArray *H = [NSMutableArray array];
            for (int r=0;r<3;++r) [H addObject:@[@(result.homography.at<double>(r,0)),@(result.homography.at<double>(r,1)),@(result.homography.at<double>(r,2))]];
            NSDictionary *record = @{@"schema":@"ios_recognition_v1", @"verified_hexes":@(result.verifiedHexes), @"harbor_regions_complete":@(result.harborRegionsComplete), @"frame_clipped":@(result.frameClipped), @"tiles":tiles,
                @"calibration_mode":@(result.mode.c_str()), @"fit_residual":@(result.residual), @"homography":H,
                @"warning":@(result.warning.c_str()), @"opencv_version":@CV_VERSION,
                @"template_source":@"Tinos OFL fixed glyph prototypes with ink-color and pip support", @"terrain_method":@"local_border_normalized_hsv_texture_v2", @"processing_seconds":@(std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()),
                @"orientation_confirmed":@NO, @"ready_for_controller":@NO};
            NSData *json = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingSortedKeys error:&failure];
            if (json) {
                cv::Mat sampling = cv::Mat::zeros(result.warped.size(),result.warped.type()); result.warped.copyTo(sampling,result.sampling);
                output = @{@"json":json, @"warped":png(result.warped), @"overlay":png(result.overlay), @"sampling":png(sampling)};
            }
        } catch (const std::exception &e) {
            failure = [NSError errorWithDomain:@"BoardCV" code:1 userInfo:@{NSLocalizedDescriptionKey:@(e.what())}];
        }
    }
    if (error) *error = failure;
    return output;
}
// Calibrate locally without terrain inference, then render a high-resolution cloud input.
+ (NSDictionary<NSString *, NSData *> *)calibrateImage:(NSData *)imageData
    corners:(NSArray<NSArray<NSNumber *> *> *)corners rotation:(NSInteger)rotation
    resources:(NSURL *)resourcesURL error:(NSError **)error {
    NSError *failure = nil;
    NSDictionary<NSString *, NSData *> *output = nil;
    @autoreleasepool {
        try {
            cv::Mat image = decode(imageData);
            std::vector<cv::Point2f> manual;
            for (id raw in array(corners)) {
                NSArray *point = numericVector(raw, 2);
                double x = [point[0] doubleValue], y = [point[1] doubleValue];
                if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || x > 1 || y < 0 || y > 1)
                    throw std::runtime_error("Manual corners must be inside the image.");
                manual.emplace_back(x * image.cols, y * image.rows);
            }
            auto reference = cv::imread([resourcesURL URLByAppendingPathComponent:@"reference_board.jpeg"].path.UTF8String);
            // Only sea-frame geometry/artwork is used. No terrain or token recognition.
            auto result = boardcv::calibrate(image, cv::Mat(), manual, reference);
            cv::Mat rotationH = cv::Mat::eye(3, 3, CV_64F);
            auto affine = cv::getRotationMatrix2D(cv::Point2f(550,550), -60 * (rotation % 6), 1);
            affine.copyTo(rotationH(cv::Rect(0,0,3,2)));
            cv::Mat h = rotationH * result.homography;
            // Render directly from the imported image at 2x the CV grid resolution.
            cv::Mat scale = (cv::Mat_<double>(3,3) << 2,0,0,0,2,0,0,0,1);
            cv::Mat warped, overlay;
            cv::warpPerspective(image, warped, scale * h, cv::Size(2200,2200));
            cv::warpPerspective(image, overlay, h, cv::Size(1100,1100));
            for (const auto &tile : boardcv::grid()) {
                cv::polylines(overlay, std::vector<std::vector<cv::Point>>{tile.polygon}, true, cv::Scalar(220,40,230), 2, cv::LINE_AA);
                cv::putText(overlay, tile.id, tile.center + cv::Point2f(-26,-45), cv::FONT_HERSHEY_SIMPLEX, .45, cv::Scalar(255,255,255), 2, cv::LINE_AA);
            }
            NSDictionary *record = @{@"mode":@(result.mode.c_str()), @"residual":@(result.residual),
                @"warning":@(result.warning.c_str()), @"rotation":@(rotation % 6)};
            NSData *json = [NSJSONSerialization dataWithJSONObject:record options:0 error:&failure];
            if (json) output = @{@"warped":png(warped), @"overlay":png(overlay), @"json":json};
        } catch (const std::exception &e) {
            failure = [NSError errorWithDomain:@"BoardCV" code:1 userInfo:@{NSLocalizedDescriptionKey:@(e.what())}];
        }
    }
    if (error) *error = failure;
    return output;
}
@end
