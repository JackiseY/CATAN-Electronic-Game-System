#import <Foundation/Foundation.h>
#include "CVCore.hpp"
#include <chrono>
#include <iostream>

static id json(NSString *path) {
    NSData *data = [NSData dataWithContentsOfFile:path];
    if (!data) throw std::runtime_error("Could not read JSON input.");
    id value = [NSJSONSerialization JSONObjectWithData:data options:NSJSONReadingFragmentsAllowed error:nil];
    if (!value) throw std::runtime_error("Invalid JSON input.");
    return value;
}
int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 4) { std::cerr << "Usage: native_runner IMAGE REFERENCE_OR_DASH OUTPUT [CORNERS_JSON] [--no-frame]\n"; return 2; }
        try {
            NSDictionary *config = json(@"Resources/terrain_profiles.json");
            std::vector<boardcv::Profile> profiles;
            for (NSString *name in [[config[@"profiles"] allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
                boardcv::Profile p; p.name = name.UTF8String;
                for (NSArray *v in config[@"profiles"][name]) p.hsv.emplace_back([v[0] doubleValue],[v[1] doubleValue],[v[2] doubleValue]);
                for (NSArray *v in config[@"appearance_profiles"][name]) {
                    if (v.count != 5) throw std::runtime_error("Invalid terrain appearance profile.");
                    p.appearance.emplace_back([v[0] doubleValue], [v[1] doubleValue], [v[2] doubleValue], [v[3] doubleValue], [v[4] doubleValue]);
                }
                profiles.push_back(p);
            }
            NSArray *s=config[@"distance_scales"];
            cv::Vec3d scales([s[0] doubleValue],[s[1] doubleValue],[s[2] doubleValue]);
            std::vector<boardcv::GlyphTemplate> templates;
            for (NSDictionary *item in json(@"Resources/Templates/manifest.json")) {
                std::string path = [@"Resources/Templates/" stringByAppendingString:item[@"file"]].UTF8String;
                templates.push_back({[item[@"number"] intValue],cv::imread(path,cv::IMREAD_GRAYSCALE)});
            }
            cv::Mat source=cv::imread(argv[1]), reference;
            if (std::string(argv[2])!="-") reference=cv::imread(argv[2]);
            std::vector<cv::Point2f> manual;
            if (argc>4) for (NSArray *p in json(@(argv[4]))) manual.emplace_back([p[0] doubleValue],[p[1] doubleValue]);
            auto start=std::chrono::steady_clock::now();
            const bool useFrame = argc < 6 || std::string(argv[5]) != "--no-frame";
            auto result=boardcv::recognize(source,reference,manual,profiles,scales,templates,useFrame ? cv::imread("Resources/reference_board.jpeg") : cv::Mat());
            double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
            NSMutableArray *tiles=[NSMutableArray array];
            for (auto &t:result.tiles) [tiles addObject:@{@"tile_id":@(t.id.c_str()),@"row":@(t.row),@"col":@(t.col),
                @"terrain":t.terrain.empty()?(id)[NSNull null]:@(t.terrain.c_str()),@"number":t.number?(id)@(t.number):[NSNull null],
                @"candidate_number":t.candidate?(id)@(t.candidate):[NSNull null],@"number_status":@(t.numberStatus.c_str()),
                @"terrain_score":@(t.terrainScore),@"number_score":@(t.numberScore),@"number_margin":@(t.margin),@"observed_pip_components":@(t.pipCount),@"possible_occlusion":@(t.occlusion),
                @"token_detected":@(t.token),@"hsv":@[@(t.hsv[0]),@(t.hsv[1]),@(t.hsv[2])],@"appearance":@[@(t.appearance[0]),@(t.appearance[1]),@(t.appearance[2]),@(t.appearance[3]),@(t.appearance[4])],@"sampled_pixels":@(t.sampledPixels)}];
            NSMutableArray *homography=[NSMutableArray array];
            for(int row=0;row<3;++row) [homography addObject:@[@(result.homography.at<double>(row,0)),@(result.homography.at<double>(row,1)),@(result.homography.at<double>(row,2))]];
            NSDictionary *record=@{@"homography":homography,@"tiles":tiles,@"calibration_mode":@(result.mode.c_str()),@"fit_residual":@(result.residual),@"warning":@(result.warning.c_str()),@"processing_seconds":@(seconds)};
            NSString *output=@(argv[3]); [[NSFileManager defaultManager] createDirectoryAtPath:output withIntermediateDirectories:YES attributes:nil error:nil];
            NSData *data=[NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingPrettyPrinted|NSJSONWritingSortedKeys error:nil];
            [data writeToFile:[output stringByAppendingPathComponent:@"result.json"] atomically:YES];
            for (auto &t:result.tiles) if (!t.tokenCrop.empty()) cv::imwrite(std::string(argv[3])+"/"+t.id+"_token.png",t.tokenCrop);
            cv::imwrite(std::string(argv[3])+"/overlay.jpg",result.overlay);
            cv::imwrite(std::string(argv[3])+"/warped.jpg",result.warped);
            std::cout << "Processed 19 tiles (" << result.mode << ") in " << seconds << " seconds\n";
            return 0;
        } catch (const std::exception &e) { std::cerr << e.what() << "\n"; return 1; }
    }
}
