#include "themes.hpp"
#include <iterator>

namespace {
using S = Season;
using M = Motif;
using D = Drift;
using F = Flight;
constexpr Theme themes[] = {
    {L"圣诞节", L"圣诞树", L"驯鹿雪橇", S::Winter, M::Snowflake, D::Snow, F::Lanterns, 0xff306c56, 0xffc54342, 0xffffdf89},
    {L"元旦", L"迎新烟花", L"迎新灯阵", S::Winter, M::Firework, D::Star, F::Lanterns, 0xff414d76, 0xfff17968, 0xffffd481},
    {L"除夕", L"守岁宫灯", L"守岁灯会", S::Winter, M::Lantern, D::Spark, F::Lanterns, 0xff813c36, 0xffe34e42, 0xffffc366},
    {L"春节", L"迎春梅枝", L"春灯送福", S::Spring, M::Blossom, D::Spark, F::Lanterns, 0xff87372b, 0xffee5242, 0xffffcd72},
    {L"元宵节", L"兔子灯", L"上元花灯", S::Spring, M::RabbitLantern, D::Star, F::Lanterns, 0xff8e4653, 0xfff68375, 0xffffdc86},
    {L"龙抬头", L"青龙", L"青龙出游", S::Spring, M::Dragon, D::Rain, F::DancingDragon, 0xff256b66, 0xff57b49a, 0xffffd186},
    {L"植树节", L"小树苗", L"春燕衔种", S::Spring, M::Sapling, D::Leaf, F::Birds, 0xff346747, 0xff75ad64, 0xffddea98},
    {L"劳动节", L"金麦穗", L"丰收彩鸢", S::Spring, M::Grain, D::Grain, F::Kite, 0xff8d542e, 0xffecab43, 0xffffdf89},
    {L"儿童节", L"纸风车", L"彩鸢巡游", S::Summer, M::Pinwheel, D::Petal, F::Kite, 0xff536298, 0xffed829c, 0xff8be0d8},
    {L"端午节", L"竞渡龙舟", L"龙舟送粽", S::Summer, M::Boat, D::Leaf, F::DragonBoat, 0xff266854, 0xff68aa73, 0xffffd46e},
    {L"七夕", L"喜鹊", L"双鹊渡星河", S::Summer, M::Magpie, D::Star, F::Birds, 0xff474568, 0xffae93dd, 0xffffcddd},
    {L"中秋节", L"玉兔望月", L"玉兔送桂", S::Autumn, M::MoonRabbit, D::Petal, F::Moon, 0xff6b5064, 0xffeab856, 0xffffe5a6},
    {L"国庆节", L"团锦结", L"流金灯阵", S::Autumn, M::Knot, D::Ribbon, F::Lanterns, 0xff993b3a, 0xffee5850, 0xffffd956},
    {L"重阳节", L"重阳山色", L"秋雁登高", S::Autumn, M::Summit, D::Petal, F::Birds, 0xff67556a, 0xffd99d53, 0xffffd785},
    {L"腊八节", L"腊八粥", L"腊月暖灯", S::Winter, M::Bowl, D::Grain, F::Lanterns, 0xff854b49, 0xffc78567, 0xffffdb9f},
    {L"立春", L"新芽", L"春燕报春", S::Spring, M::Sapling, D::Leaf, F::Birds, 0xff467447, 0xff91c465, 0xffe2e99c},
    {L"雨水", L"雨珠", L"烟雨轻舟", S::Spring, M::Dew, D::Rain, F::Skiff, 0xff416a78, 0xff82bbc4, 0xffc2e5d1},
    {L"惊蛰", L"醒蛙", L"听雷纸鸢", S::Spring, M::Frog, D::Rain, F::Kite, 0xff456641, 0xff83b362, 0xffd8d58a},
    {L"春分", L"燕子风筝", L"双鸢乘风", S::Spring, M::Kite, D::Petal, F::Kite, 0xff556a85, 0xffde8b96, 0xffffde9e},
    {L"清明", L"垂柳", L"柳岸归舟", S::Spring, M::Willow, D::Rain, F::Skiff, 0xff476d63, 0xff84ac81, 0xffc9d7ac},
    {L"谷雨", L"谷苗", L"布谷催耕", S::Spring, M::Paddy, D::Rain, F::Birds, 0xff61724b, 0xff9db863, 0xffe6db90},
    {L"立夏", L"新荷", L"荷塘小舟", S::Summer, M::LotusLeaf, D::Petal, F::Skiff, 0xff467e73, 0xff8eb590, 0xffd5e5ad},
    {L"小满", L"青麦", L"麦田纸鸢", S::Summer, M::Grain, D::Leaf, F::Kite, 0xff5c824e, 0xffa6c06a, 0xffe7dd92},
    {L"芒种", L"垂穗", L"麦浪归舟", S::Summer, M::Grain, D::Grain, F::Skiff, 0xff83703d, 0xffd9ad59, 0xffffdf88},
    {L"夏至", L"莲花", L"采莲舟", S::Summer, M::Lotus, D::Star, F::Skiff, 0xff357c75, 0xffdc7892, 0xfff8dfaa},
    {L"小暑", L"鸣蝉", L"穿林飞燕", S::Summer, M::Cicada, D::Spark, F::Birds, 0xff546b49, 0xffb2a26a, 0xffe8ec99},
    {L"大暑", L"消暑蒲扇", L"避暑轻舟", S::Summer, M::Fan, D::Rain, F::Skiff, 0xff347a66, 0xffa2b879, 0xffe9dfa2},
    {L"立秋", L"梧桐叶", L"知秋纸鸢", S::Autumn, M::Leaf, D::Leaf, F::Kite, 0xff865a3c, 0xffd18b48, 0xffffcf76},
    {L"处暑", L"归燕", L"归燕南飞", S::Autumn, M::Swallow, D::Leaf, F::Birds, 0xff475c75, 0xffa58a6e, 0xffecc599},
    {L"白露", L"蒹葭", L"芦汀白鹭", S::Autumn, M::Reed, D::Rain, F::Birds, 0xff5e776d, 0xffb4b48f, 0xffe0eee1},
    {L"秋分", L"秋收稻穗", L"稻香归舟", S::Autumn, M::Grain, D::Grain, F::Skiff, 0xff8a6839, 0xffddad53, 0xfff9df91},
    {L"寒露", L"凝露秋叶", L"寒塘雁影", S::Autumn, M::Dew, D::Leaf, F::Birds, 0xff596b76, 0xff95b3af, 0xffd2e7d9},
    {L"霜降", L"霜染红叶", L"丹枫纸鸢", S::Autumn, M::Leaf, D::Snow, F::Kite, 0xff85554e, 0xffce7055, 0xffffc093},
    {L"立冬", L"暖碗", L"入冬暖灯", S::Winter, M::Bowl, D::Leaf, F::Lanterns, 0xff4c6576, 0xff9fb9bd, 0xfff3d4a0},
    {L"小雪", L"六瓣雪晶", L"初雪飞鸢", S::Winter, M::Snowflake, D::Snow, F::Kite, 0xff60788b, 0xffadced5, 0xfff2f5e7},
    {L"大雪", L"雪岭", L"雪岭寒舟", S::Winter, M::Summit, D::Snow, F::Skiff, 0xff4c6780, 0xff9dbacf, 0xffedf5ff},
    {L"冬至", L"冬至饺子", L"团圆灯阵", S::Winter, M::Dumpling, D::Snow, F::Lanterns, 0xff805d53, 0xffe2bc88, 0xffffe4b4},
    {L"小寒", L"寒梅", L"探梅飞鸟", S::Winter, M::Plum, D::Snow, F::Birds, 0xff664c5b, 0xffc47b8c, 0xffefcbbb},
    {L"大寒", L"冰凌", L"岁末月舟", S::Winter, M::Icicle, D::Star, F::Moon, 0xff495f87, 0xff93afcd, 0xffd6e8ef}
};
static_assert(std::size(themes) == static_cast<int>(ThemeId::Count));
}

const Theme& themeInfo(ThemeId id) { return themes[static_cast<int>(id)]; }
