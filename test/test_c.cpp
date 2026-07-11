#include "gtest/gtest.h"
#include <cstring>
#include <kiwi/capi.h>
#include "common.h"

kiwi_h reuse_kiwi_instance()
{
	static kiwi_h kw = kiwi_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, 0);
	return kw;
}

TEST(KiwiC, InitClose) 
{
	kiwi_h kw = kiwi_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, 0);
	EXPECT_NE(kw, nullptr);
	EXPECT_EQ(kiwi_close(kw), 0);
}

TEST(KiwiC, BuilderInitClose)
{
	kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	EXPECT_NE(kb, nullptr);
	kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
	EXPECT_NE(kw, nullptr);
	EXPECT_EQ(kiwi_builder_close(kb), 0);
	EXPECT_EQ(kiwi_close(kw), 0);
}

TEST(KiwiC, BuilderAddWords)
{
	kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	EXPECT_NE(kb, nullptr);
	EXPECT_EQ(kiwi_builder_add_word(kb, KWORD8, "NNP", 0.0), 0);
	kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
	EXPECT_NE(kw, nullptr);
	EXPECT_EQ(kiwi_builder_close(kb), 0);
	
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL, };
	kiwi_res_h res = kiwi_analyze(kw, KWORD8, 1, option, nullptr);
	EXPECT_NE(res, nullptr);
	const char* word = kiwi_res_form(res, 0, 0);
	EXPECT_NE(word, nullptr);
	EXPECT_EQ(strcmp(word, KWORD8), 0);
	EXPECT_EQ(kiwi_res_close(res), 0);
	EXPECT_EQ(kiwi_close(kw), 0);
}

int mt_reader(int idx, char* buf, void* user)
{
	auto& data = *(std::vector<std::string>*)user;
	if (idx >= data.size()) return 0;
	if (buf == nullptr) return data[idx].size() + 1;
	std::memcpy(buf, data[idx].c_str(), data[idx].size() + 1);
	return 0;
}

int mt_receiver(int idx, kiwi_res_h res, void* user)
{
	kiwi_res_close(res);
	return 0;
}

TEST(KiwiC, AnalyzeMultithread)
{
	auto data = loadTestCorpus();
	kiwi_h kw = kiwi_init(MODEL_PATH, 2, KIWI_BUILD_DEFAULT, 0);
	EXPECT_NE(kw, nullptr);
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL, };
	EXPECT_EQ(kiwi_analyze_m(kw, mt_reader, mt_receiver, &data, 1, option), data.size());
	EXPECT_EQ(kiwi_close(kw), 0);
}

TEST(KiwiC, Issue71_SentenceSplit_u16)
{
	kiwi_h kw = reuse_kiwi_instance();

	const char16_t str[] = u"다녀온 후기\n\n<강남 토끼정에 다녀왔습니다.> 음식도 맛있었어요 다만 역시 토끼정 본점 답죠?ㅎㅅㅎ 그 맛이 크으.. 아주 맛있었음...! ^^";
	const char16_t* ref[] = {
		u"다녀온 후기",
		u"<강남 토끼정에 다녀왔습니다.>",
		u"음식도 맛있었어요",
		u"다만 역시 토끼정 본점 답죠?ㅎㅅㅎ",
		u"그 맛이 크으..",
		u"아주 맛있었음...! ^^",
	};
	const int ref_len = sizeof(ref) / sizeof(ref[0]);

	kiwi_ss_h res = kiwi_split_into_sents_w(kw, (const kchar16_t*)str, KIWI_MATCH_ALL_WITH_NORMALIZING, nullptr);
	EXPECT_NE(res, nullptr);
	EXPECT_EQ(kiwi_ss_size(res), ref_len);
	
	for (int i = 0; i < ref_len; ++i)
	{
		std::u16string sent{ str + kiwi_ss_begin_position(res, i), str + kiwi_ss_end_position(res, i) };
		EXPECT_EQ(sent, ref[i]);
	}

	EXPECT_EQ(kiwi_ss_close(res), 0);
}

TEST(KiwiC, Issue71_SentenceSplit_u8)
{
	kiwi_h kw = reuse_kiwi_instance();

	const char str[] = u8"다녀온 후기\n\n<강남 토끼정에 다녀왔습니다.> 음식도 맛있었어요 다만 역시 토끼정 본점 답죠?ㅎㅅㅎ 그 맛이 크으.. 아주 맛있었음...! ^^";
	const char* ref[] = {
		u8"다녀온 후기",
		u8"<강남 토끼정에 다녀왔습니다.>",
		u8"음식도 맛있었어요",
		u8"다만 역시 토끼정 본점 답죠?ㅎㅅㅎ",
		u8"그 맛이 크으..",
		u8"아주 맛있었음...! ^^",
	};
	const int ref_len = sizeof(ref) / sizeof(ref[0]);

	kiwi_ss_h res = kiwi_split_into_sents(kw, str, KIWI_MATCH_ALL_WITH_NORMALIZING, nullptr);
	EXPECT_NE(res, nullptr);
	EXPECT_EQ(kiwi_ss_size(res), ref_len);

	for (int i = 0; i < ref_len; ++i)
	{
		std::string sent{ str + kiwi_ss_begin_position(res, i), str + kiwi_ss_end_position(res, i) };
		EXPECT_EQ(sent, ref[i]);
	}

	EXPECT_EQ(kiwi_ss_close(res), 0);
}

int kb_replacer(const char* input, int size, char* output, void* user_data)
{
	if (!output) return size + 1; // add one for null-terminating character

	strncpy(output, input, size);
	if (strcmp(input + size - 3, u8"요") == 0)
	{
		strncpy(output + size - 3, u8"용", 3);
	}
	return 0;
}

TEST(KiwiC, AddRule)
{
	kiwi_h okw = reuse_kiwi_instance();
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, };
	kiwi_res_h ores = kiwi_analyze(okw, u8"했어요! 하잖아요! 할까요? 좋아요!", 1, option, nullptr);

	{
		kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT & ~KIWI_BUILD_LOAD_TYPO_DICT, KIWI_DIALECT_STANDARD);

		EXPECT_GT(kiwi_builder_add_rule(kb, "ef", kb_replacer, nullptr, 0), 0);
		
		kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
		kiwi_res_h res = kiwi_analyze(kw, u8"했어용! 하잖아용! 할까용? 좋아용!", 1, option, nullptr);
		EXPECT_EQ(kiwi_res_prob(ores, 0), kiwi_res_prob(res, 0));
		kiwi_res_close(res);
		kiwi_close(kw);
		kiwi_builder_close(kb);
	}

	{
		kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT & ~KIWI_BUILD_LOAD_TYPO_DICT, KIWI_DIALECT_STANDARD);

		EXPECT_GT(kiwi_builder_add_rule(kb, "ef", kb_replacer, nullptr, -1), 0);

		kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
		kiwi_res_h res = kiwi_analyze(kw, u8"했어용! 하잖아용! 할까용? 좋아용!", 1, option, nullptr);
		EXPECT_FLOAT_EQ(kiwi_res_prob(ores, 0) - 4, kiwi_res_prob(res, 0));
		kiwi_res_close(res);
		kiwi_close(kw);
		kiwi_builder_close(kb);
	}

	kiwi_res_close(ores);
}

TEST(KiwiC, AddPreAnalyzedWord)
{
	kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	const char* morphs[] = {
		u8"뜅기", u8"었", u8"어",
	};
	const char* pos[] = {
		"vv", "ep", "ef",
	};

	EXPECT_NE(kiwi_builder_add_pre_analyzed_word(kb, u8"뜅겼어", 3, morphs, pos, 0, nullptr), 0);

	kiwi_builder_add_alias_word(kb, u8"뜅기", "vv", -1, u8"튕기");
	EXPECT_EQ(kiwi_builder_add_pre_analyzed_word(kb, u8"뜅겼어", 3, morphs, pos, 0, nullptr), 0);

	kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, };
	kiwi_res_h res = kiwi_analyze(kw, u8"뜅겼어...", 1, option, nullptr);
	
	ASSERT_GE(kiwi_res_word_num(res, 0), 4);
	EXPECT_STREQ(kiwi_res_form(res, 0, 0), u8"뜅기");
	EXPECT_STREQ(kiwi_res_tag(res, 0, 0), "VV");
	EXPECT_STREQ(kiwi_res_form(res, 0, 1), u8"었");
	EXPECT_STREQ(kiwi_res_tag(res, 0, 1), "EP");
	EXPECT_STREQ(kiwi_res_form(res, 0, 2), u8"어");
	EXPECT_STREQ(kiwi_res_tag(res, 0, 2), "EF");
	EXPECT_STREQ(kiwi_res_form(res, 0, 3), u8"...");
	EXPECT_STREQ(kiwi_res_tag(res, 0, 3), "SF");
	
	kiwi_res_close(res);
	kiwi_close(kw);
	kiwi_builder_close(kb);
}

TEST(KiwiC, Joiner)
{
	kiwi_h okw = reuse_kiwi_instance();
	kiwi_joiner_h joiner;

	joiner = kiwi_new_joiner(okw, 1);
	EXPECT_EQ(kiwi_joiner_add(joiner, "시동", "NNG", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "를", "JKO", 1), 0);
	EXPECT_EQ(kiwi_joiner_get(joiner), std::string{ u8"시동을" });
	EXPECT_EQ(kiwi_joiner_close(joiner), 0);

	joiner = kiwi_new_joiner(okw, 1);
	EXPECT_EQ(kiwi_joiner_add(joiner, "시도", "NNG", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "를", "JKO", 1), 0);
	EXPECT_EQ(kiwi_joiner_get(joiner), std::string{ u8"시도를" });
	EXPECT_EQ(kiwi_joiner_close(joiner), 0);

	joiner = kiwi_new_joiner(okw, 1);
	EXPECT_EQ(kiwi_joiner_add(joiner, "길", "NNG", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "을", "JKO", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "걷", "VV", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "어요", "EF", 1), 0);
	EXPECT_EQ(kiwi_joiner_get(joiner), std::string{ u8"길을 걸어요" });
	EXPECT_EQ(kiwi_joiner_close(joiner), 0);

	joiner = kiwi_new_joiner(okw, 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "길", "NNG", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "을", "JKO", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "걷", "VV", 1), 0);
	EXPECT_EQ(kiwi_joiner_add(joiner, "어요", "EF", 1), 0);
	EXPECT_EQ(kiwi_joiner_get(joiner), std::string{ u8"길을 걷어요" });
	EXPECT_EQ(kiwi_joiner_close(joiner), 0);
}

TEST(KiwiC, Regularity)
{
	kiwi_h okw = reuse_kiwi_instance();
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, };
	kiwi_res_h r = kiwi_analyze(okw, "걷었다", 1, option, nullptr);

	EXPECT_STREQ(kiwi_res_tag(r, 0, 0), "VV-R");

	EXPECT_EQ(kiwi_res_close(r), 0);
}

TEST(KiwiC, AnalyzeBasicTypoSet)
{
	kiwi_h okw = reuse_kiwi_instance(), typo_kw;
	kiwi_builder_h builder = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	typo_kw = kiwi_builder_build(builder, nullptr, 0);
	kiwi_config_t config = kiwi_get_global_config(typo_kw);
	config.typo_cost_weight = 5;
	kiwi_set_global_config(typo_kw, config);

	kiwi_prepared_typo_h ptt = kiwi_typo_prepare(kiwi_typo_get_default(KIWI_TYPO_BASIC_TYPO_SET));

	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING | KIWI_MATCH_OOV_CHR_FREQ_MODEL, };
	option.typo_transformer = ptt;
	option.typo_threshold = 2.5;
	kiwi_res_h o, c;
	for (const char* s : { u8"외않됀데?", u8"나 죰 도와죠.", u8"잘했따", u8"외구거 공부", u8"맗은 믈을 마셧다!" })
	{
		o = kiwi_analyze(okw, s, 1, option, nullptr);
		c = kiwi_analyze(typo_kw, s, 1, option, nullptr);
		EXPECT_TRUE(kiwi_res_prob(o, 0) < kiwi_res_prob(c, 0));
		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_res_close(c), 0);
	}

	EXPECT_EQ(kiwi_prepared_typo_close(ptt), 0);
	EXPECT_EQ(kiwi_builder_close(builder), 0);
	EXPECT_EQ(kiwi_close(typo_kw), 0);
}

TEST(KiwiC, CustomTypoSet)
{
	kiwi_h okw = reuse_kiwi_instance(), typo_kw;
	kiwi_builder_h builder = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	kiwi_typo_h basic_typo = kiwi_typo_get_default(KIWI_TYPO_BASIC_TYPO_SET),
		continual_typo = kiwi_typo_get_default(KIWI_TYPO_CONTINUAL_TYPO_SET),
		lengthening_typo = kiwi_typo_get_default(KIWI_TYPO_LENGTHENING_TYPO_SET),
		custom_typo = kiwi_typo_init();

	kiwi_typo_update(custom_typo, basic_typo);
	kiwi_typo_update(custom_typo, continual_typo);
	kiwi_typo_update(custom_typo, lengthening_typo);

	kiwi_prepared_typo_h ptt = kiwi_typo_prepare(custom_typo);

	typo_kw = kiwi_builder_build(builder, nullptr, 0);
	kiwi_config_t config = kiwi_get_global_config(typo_kw);
	config.typo_cost_weight = 5;
	kiwi_set_global_config(typo_kw, config);

	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING | KIWI_MATCH_OOV_CHR_FREQ_MODEL, };
	option.typo_transformer = ptt;
	option.typo_threshold = 2.5;
	kiwi_res_h o, c;
	for (const char* s : { u8"외않됀데?", u8"나 죰 도와죠.", u8"자알했따", u8"외구거 공부", u8"맗은 믈을 마셧다!" })
	{
		o = kiwi_analyze(okw, s, 1, option, nullptr);
		c = kiwi_analyze(typo_kw, s, 1, option, nullptr);
		EXPECT_TRUE(kiwi_res_prob(o, 0) < kiwi_res_prob(c, 0));
		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_res_close(c), 0);
	}

	EXPECT_EQ(kiwi_prepared_typo_close(ptt), 0);
	EXPECT_EQ(kiwi_typo_close(custom_typo), 0);
	EXPECT_EQ(kiwi_builder_close(builder), 0);
	EXPECT_EQ(kiwi_close(typo_kw), 0);
}

TEST(KiwiC, Tokenizer)
{
	kiwi_h okw = reuse_kiwi_instance();
	kiwi_swtokenizer_h swt = kiwi_swt_init("test/written.tokenizer.json", okw);
	EXPECT_NE(swt, nullptr);
	for (auto c : {
		u8"",
		u8"한국어에 특화된 토크나이저입니다.",
		u8"감사히 먹겠습니당!",
		u8"노래진 손톱을 봤던걸요.",
		u8"제임스웹우주천체망원경",
		u8"그만해여~",
		})
	{
		int token_size = kiwi_swt_encode(swt, c, -1, nullptr, 0, nullptr, 0);
		EXPECT_GE(token_size, 0);
		int* token_ids_buf = (int*)malloc(token_size * sizeof(int));
		EXPECT_GE(kiwi_swt_encode(swt, c, -1, token_ids_buf, token_size, nullptr, 0), 0);

		int char_size = kiwi_swt_decode(swt, token_ids_buf, token_size, nullptr, 0);
		EXPECT_GE(char_size, 0);
		char* char_buf = (char*)malloc(char_size + 1);
		EXPECT_GE(kiwi_swt_decode(swt, token_ids_buf, token_size, char_buf, char_size), 0);
		char_buf[char_size] = 0;

		EXPECT_STREQ(c, char_buf);

		free(char_buf);
		free(token_ids_buf);
	}
	

	EXPECT_EQ(kiwi_swt_close(swt), 0);
}

TEST(KiwiC, Blocklist)
{
	kiwi_h okw = reuse_kiwi_instance();
	auto str = u"좋아하다.";
	{
		kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, };
		kiwi_res_h o = kiwi_analyze_w(okw, (const kchar16_t*)str, 1, option, nullptr);
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 0), std::u16string{ u"좋아하" });
		EXPECT_EQ(kiwi_res_close(o), 0);
	}

	{
		kiwi_morphset_h ms = kiwi_new_morphset(okw);
		EXPECT_GT(kiwi_morphset_add_w(ms, (const kchar16_t*)u"좋아하", nullptr), 0);
		kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, ms };
		kiwi_res_h o = kiwi_analyze_w(okw, (const kchar16_t*)str, 1, option, nullptr);
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 0), std::u16string{ u"좋" });
		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_morphset_close(ms), 0);
	}
}

TEST(KiwiC, Pretokenized)
{
	kiwi_h okw = reuse_kiwi_instance();
	auto str = u"드디어패트와 매트가 2017년에 국내 개봉했다. 패트와매트는 2016년...";
	auto u8str = u8"드디어패트와 매트가 2017년에 국내 개봉했다. 패트와매트는 2016년...";
	kiwi_analyze_option_t option = { KIWI_MATCH_ALL_WITH_NORMALIZING, };

	{
		auto pretokenized = kiwi_pt_init();
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 9, 25), 0);
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 29, 36), 1);
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 80, 87), 2);
		
		kiwi_res_h o = kiwi_analyze(okw, u8str, 1, option, pretokenized);

		EXPECT_EQ(kiwi_res_form(o, 0, 1), std::string{ u8"패트와 매트" });
		EXPECT_EQ(kiwi_res_form(o, 0, 3), std::string{ u8"2017년" });
		EXPECT_EQ(kiwi_res_form(o, 0, 13), std::string{ u8"2016년" });

		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_pt_close(pretokenized), 0);
	}

	{
		auto pretokenized = kiwi_pt_init();
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 3, 9), 0);
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 11, 16), 1);
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 34, 39), 2);

		kiwi_res_h o = kiwi_analyze_w(okw, (const kchar16_t*)str, 1, option, pretokenized);

		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 1), std::u16string{ u"패트와 매트" });
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 3), std::u16string{ u"2017년" });
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 13), std::u16string{ u"2016년" });

		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_pt_close(pretokenized), 0);
	}

	{
		auto pretokenized = kiwi_pt_init();
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 27, 29), 0);
		EXPECT_EQ(kiwi_pt_add_token_to_span_w(pretokenized, 0, (const kchar16_t*)u"페트", "nnb", 0, 2), 0);

		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 30, 32), 1);
		EXPECT_EQ(kiwi_pt_add_span(pretokenized, 21, 24), 2);
		EXPECT_EQ(kiwi_pt_add_token_to_span_w(pretokenized, 2, (const kchar16_t*)u"개봉하", "vv", 0, 3), 0);
		EXPECT_EQ(kiwi_pt_add_token_to_span_w(pretokenized, 2, (const kchar16_t*)u"었", "ep", 2, 3), 0);

		kiwi_res_h o = kiwi_analyze_w(okw, (const kchar16_t*)str, 1, option, pretokenized);

		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 7), std::u16string{ u"개봉하" });
		EXPECT_STREQ(kiwi_res_tag(o, 0, 7), "VV");
		EXPECT_EQ(kiwi_res_token_info(o, 0, 7)->chr_position, 21);
		EXPECT_EQ(kiwi_res_token_info(o, 0, 7)->length, 3);
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 8), std::u16string{ u"었" });
		EXPECT_STREQ(kiwi_res_tag(o, 0, 8), "EP");
		EXPECT_EQ(kiwi_res_token_info(o, 0, 8)->chr_position, 23);
		EXPECT_EQ(kiwi_res_token_info(o, 0, 8)->length, 1);
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 11), std::u16string{ u"페트" });
		EXPECT_STREQ(kiwi_res_tag(o, 0, 11), "NNB");
		EXPECT_EQ((const char16_t*)kiwi_res_form_w(o, 0, 13), std::u16string{ u"매트" });
		EXPECT_STREQ(kiwi_res_tag(o, 0, 13), "NNG");

		EXPECT_EQ(kiwi_res_close(o), 0);
		EXPECT_EQ(kiwi_pt_close(pretokenized), 0);
	}
}

TEST(KiwiC, ScriptName)
{
	EXPECT_STREQ(kiwi_get_script_name(0), "Unknown");
	EXPECT_STREQ(kiwi_get_script_name(1), "Latin");
	EXPECT_STREQ(kiwi_get_script_name(30), "Hangul");
}

TEST(KiwiC, FindMorphemesWithPrefix)
{
	kiwi_h kiwi = reuse_kiwi_instance();
	unsigned int morphmes[10];
	int ret = kiwi_find_morphemes_with_prefix(kiwi, u8"키", nullptr, -1, morphmes, 10);
	EXPECT_GT(ret, 0);
	const char* forms[4] = {
		kiwi_get_morpheme_form(kiwi, morphmes[0]),
		kiwi_get_morpheme_form(kiwi, morphmes[1]),
		kiwi_get_morpheme_form(kiwi, morphmes[2]),
		kiwi_get_morpheme_form(kiwi, morphmes[3]),
	};
	EXPECT_LE(std::string{ u8"키" }, forms[0]);
	EXPECT_LE(std::string{ forms[0] }, forms[1]);
	EXPECT_LE(std::string{ forms[1] }, forms[2]);
	EXPECT_LE(std::string{ forms[2] }, forms[3]);

	EXPECT_EQ(kiwi_free_morpheme_form(forms[0]), 0);
	EXPECT_EQ(kiwi_free_morpheme_form(forms[1]), 0);
	EXPECT_EQ(kiwi_free_morpheme_form(forms[2]), 0);
	EXPECT_EQ(kiwi_free_morpheme_form(forms[3]), 0);

	ret = kiwi_find_morphemes_with_prefix(kiwi, u8"키윜", nullptr, -1, morphmes, 10);
	EXPECT_GT(ret, 0);

	ret = kiwi_find_morphemes_with_prefix(kiwi, u8"", nullptr, -1, morphmes, 10);
	EXPECT_GT(ret, 0);
}

// Re-encodes a UTF-16 (kchar16_t) string returned by kiwi_get_morpheme_form_w back
// to UTF-8 so it can be compared against the UTF-8 accessor's result.
static std::string reencodeMorphemeFormU16(const kchar16_t* form16)
{
	std::string reencoded;
	for (const kchar16_t* p = form16; *p; ++p)
	{
		char32_t cp = *p;
		if (cp >= 0xD800 && cp <= 0xDBFF && p[1] >= 0xDC00 && p[1] <= 0xDFFF)
		{
			cp = 0x10000 + ((cp - 0xD800) << 10) + (*++p - 0xDC00);
		}
		if (cp < 0x80) reencoded.push_back((char)cp);
		else if (cp < 0x800)
		{
			reencoded.push_back((char)(0xC0 | (cp >> 6)));
			reencoded.push_back((char)(0x80 | (cp & 0x3F)));
		}
		else if (cp < 0x10000)
		{
			reencoded.push_back((char)(0xE0 | (cp >> 12)));
			reencoded.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
			reencoded.push_back((char)(0x80 | (cp & 0x3F)));
		}
		else
		{
			reencoded.push_back((char)(0xF0 | (cp >> 18)));
			reencoded.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
			reencoded.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
			reencoded.push_back((char)(0x80 | (cp & 0x3F)));
		}
	}
	return reencoded;
}

// Regression test for the UTF-16 morpheme-form accessor. Previously it copied the
// 16-bit form with wcsncpy, whose unit is wchar_t (32-bit on Linux/macOS), causing
// a heap-buffer overflow. Re-encoding the returned UTF-16 to UTF-8 and comparing to
// the UTF-8 accessor catches any truncation/corruption in the returned content.
//
// Note: the wcsncpy overflow does NOT corrupt the returned content — it writes the
// correct 16-bit units into the valid region and only over-runs the tail — so this
// equivalence check alone passes even against the buggy code. The overflow is caught
// by AddressSanitizer, but only reliably when the form is long enough for the
// over-run (2*(len+1) bytes past a len+1 buffer) to reach a poisoned redzone; short
// forms can land in allocator slack and slip past. GetMorphemeFormWLongForm below
// forces a long form so the pre-fix overflow deterministically trips ASan.
TEST(KiwiC, GetMorphemeFormW)
{
	kiwi_h kiwi = reuse_kiwi_instance();
	unsigned int morphemes[10];
	int ret = kiwi_find_morphemes_with_prefix(kiwi, u8"키", nullptr, -1, morphemes, 10);
	ASSERT_GT(ret, 0);
	for (int i = 0; i < ret; ++i)
	{
		const char* form8 = kiwi_get_morpheme_form(kiwi, morphemes[i]);
		const kchar16_t* form16 = kiwi_get_morpheme_form_w(kiwi, morphemes[i]);
		ASSERT_NE(form8, nullptr);
		ASSERT_NE(form16, nullptr);

		EXPECT_EQ(reencodeMorphemeFormU16(form16), std::string{ form8 });

		EXPECT_EQ(kiwi_free_morpheme_form(form8), 0);
		EXPECT_EQ(kiwi_free_morpheme_form((const char*)form16), 0);
	}
}

// Deterministic guard for the wcsncpy heap overflow: a long user-added form makes
// the pre-fix over-run large (here 17 units -> a 68-byte wcsncpy into a 36-byte
// buffer, 32 bytes past the end) so AddressSanitizer reliably faults on the buggy
// code, regardless of allocator rounding. The equivalence check additionally
// verifies the fixed accessor returns the exact form.
TEST(KiwiC, GetMorphemeFormWLongForm)
{
	// 17 distinct Hangul syllables so joinHangul keeps the form at 17 code units.
	const char* longForm = u8"가나다라마바사아자차카타파하거너더";

	kiwi_builder_h kb = kiwi_builder_init(MODEL_PATH, -1, KIWI_BUILD_DEFAULT, KIWI_DIALECT_STANDARD);
	ASSERT_NE(kb, nullptr);
	ASSERT_EQ(kiwi_builder_add_word(kb, longForm, "NNP", 0.0), 0);
	kiwi_h kw = kiwi_builder_build(kb, nullptr, 0);
	ASSERT_NE(kw, nullptr);
	EXPECT_EQ(kiwi_builder_close(kb), 0);

	unsigned int morphemes[8];
	int ret = kiwi_find_morphemes_with_prefix(kw, longForm, nullptr, -1, morphemes, 8);
	ASSERT_GT(ret, 0);

	bool found = false;
	for (int i = 0; i < ret; ++i)
	{
		const char* form8 = kiwi_get_morpheme_form(kw, morphemes[i]);
		const kchar16_t* form16 = kiwi_get_morpheme_form_w(kw, morphemes[i]);
		ASSERT_NE(form8, nullptr);
		ASSERT_NE(form16, nullptr);

		if (std::string{ form8 } == longForm) found = true;
		EXPECT_EQ(reencodeMorphemeFormU16(form16), std::string{ form8 });

		EXPECT_EQ(kiwi_free_morpheme_form(form8), 0);
		EXPECT_EQ(kiwi_free_morpheme_form((const char*)form16), 0);
	}
	EXPECT_TRUE(found);
	EXPECT_EQ(kiwi_close(kw), 0);
}

// The subword-tokenizer size guards must reject only genuinely out-of-range buffer
// sizes. The valid idioms — text_size == -1 (null-terminated) and null-buffer size
// queries — keep working exactly as before, so encode/decode still round-trips. The
// negative-buffer-size cases previously sign-extended to a huge size_t and wrote/read
// out of bounds; they now return KIWIERR_INVALID_INDEX instead.
TEST(KiwiC, SwtNegativeSizeGuards)
{
	kiwi_h okw = reuse_kiwi_instance();
	kiwi_swtokenizer_h swt = kiwi_swt_init("test/written.tokenizer.json", okw);
	ASSERT_NE(swt, nullptr);

	const char* text = u8"한국어에 특화된 토크나이저입니다.";

	// --- valid idioms unchanged: size query (null buffer) + text_size == -1 ---
	int token_size = kiwi_swt_encode(swt, text, -1, nullptr, 0, nullptr, 0);
	ASSERT_GT(token_size, 0);
	int* token_ids = (int*)malloc(sizeof(int) * token_size);
	EXPECT_EQ(kiwi_swt_encode(swt, text, -1, token_ids, token_size, nullptr, 0), token_size);

	int char_size = kiwi_swt_decode(swt, token_ids, token_size, nullptr, 0);
	ASSERT_GT(char_size, 0);
	char* char_buf = (char*)malloc(char_size + 1);
	EXPECT_EQ(kiwi_swt_decode(swt, token_ids, token_size, char_buf, char_size), char_size);
	char_buf[char_size] = 0;
	EXPECT_STREQ(text, char_buf); // round-trips exactly as before the patch

	// --- problem cases: negative buffer sizes now rejected (were OOB before) ---
	int offsets_buf[8];
	EXPECT_EQ(kiwi_swt_encode(swt, text, -1, token_ids, -1, nullptr, 0), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_swt_encode(swt, text, -1, token_ids, token_size, offsets_buf, -1), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_swt_decode(swt, token_ids, -1, char_buf, char_size), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_swt_decode(swt, token_ids, token_size, char_buf, -1), KIWIERR_INVALID_INDEX);

	free(char_buf);
	free(token_ids);
	EXPECT_EQ(kiwi_swt_close(swt), 0);
}

// The CoNgram size guards must reject only negative top_n / size. A negative value
// previously sign-extended to a huge size_t and defeated the internal vocab clamp,
// causing an OOB write/read; it now returns an error sentinel. Valid calls are
// unaffected — checked here via determinism, which needs no model-specific values.
TEST(KiwiC, CongNegativeSizeGuards)
{
	kiwi_h kiwi = reuse_kiwi_instance();
	unsigned int morphemes[10];
	int n = kiwi_find_morphemes_with_prefix(kiwi, u8"키", nullptr, -1, morphemes, 10);
	ASSERT_GT(n, 0);
	const unsigned int morph_id = morphemes[0];

	kiwi_similarity_pair_t out1[8], out2[8];

	// --- valid top_n unchanged: never hits the guard, and is deterministic ---
	int r1 = kiwi_cong_most_similar_words(kiwi, morph_id, out1, 5);
	int r2 = kiwi_cong_most_similar_words(kiwi, morph_id, out2, 5);
	EXPECT_NE(r1, KIWIERR_INVALID_INDEX);
	EXPECT_EQ(r1, r2);
	if (r1 > 0) EXPECT_EQ(out1[0].id, out2[0].id);

	// --- problem cases: negative top_n now rejected (were OOB writes before) ---
	EXPECT_EQ(kiwi_cong_most_similar_words(kiwi, morph_id, out1, -1), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_cong_most_similar_contexts(kiwi, 0, out1, -1), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_cong_predict_words_from_context(kiwi, 0, out1, -1), KIWIERR_INVALID_INDEX);
	EXPECT_EQ(kiwi_cong_predict_words_from_context_diff(kiwi, 0, 0, 0.5f, out1, -1), KIWIERR_INVALID_INDEX);

	// --- to_context_id: valid size deterministic; negative size returns 0 (was OOB read) ---
	const int ctx_len = n < 3 ? n : 3;
	unsigned int ctx1 = kiwi_cong_to_context_id(kiwi, morphemes, ctx_len);
	unsigned int ctx2 = kiwi_cong_to_context_id(kiwi, morphemes, ctx_len);
	EXPECT_EQ(ctx1, ctx2);
	EXPECT_EQ(kiwi_cong_to_context_id(kiwi, morphemes, -1), 0u);
}
