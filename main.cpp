#include <bits/stdc++.h>

class Encoder {
private:

    struct Level {
        int64_t price_int;
        int64_t vol_int;
        std::string price_str;
        std::string vol_str;
    };

    std::vector<Level> prev_bids;
    std::vector<Level> prev_asks;
    int64_t prev_E = 0, prev_T = 0, prev_U = 0, prev_u = 0, prev_pu = 0;
    bool has_prev = false;

    static constexpr char BASE85_ALPHABET[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()+-./<>?@[]_{},'`";

    std::string encode_base85(uint64_t n) {
        if (n == 0) return std::string(1, BASE85_ALPHABET[0]);
        std::string result;
        while (n > 0) {
            result.push_back(BASE85_ALPHABET[n % 85]);
            n /= 85;
        }
        std::reverse(result.begin(), result.end());
        return result;
    }

    uint64_t zigzag(int64_t x) {
        return (x << 1) ^ (x >> 63);
    }


    int64_t price_to_int(std::string_view s) {

        size_t dot = s.find('.');
        int64_t result = 0;
        size_t frac_digits = 0;
        if (dot == std::string_view::npos) {
            for (char c : s) result = result * 10 + (c - '0');
        } else {
            for (size_t i = 0; i < dot; i++) result = result * 10 + (s[i] - '0');
            for (size_t i = dot + 1; i < s.size(); i++) {
                result = result * 10 + (s[i] - '0');
                frac_digits++;
            }
        }

        static const int SCALE = 8;
        for (size_t i = frac_digits; i < SCALE; i++) result *= 10;
        return result;
    }

    int64_t volume_to_int(std::string_view s) {
        size_t dot = s.find('.');
        int64_t result = 0;
        size_t frac_digits = 0;
        if (dot == std::string_view::npos) {
            for (char c : s) result = result * 10 + (c - '0');
        } else {
            for (size_t i = 0; i < dot; i++) result = result * 10 + (s[i] - '0');
            for (size_t i = dot + 1; i < s.size(); i++) {
                result = result * 10 + (s[i] - '0');
                frac_digits++;
            }
        }
        static const int SCALE = 8;
        for (size_t i = frac_digits; i < SCALE; i++) result *= 10;
        return result;
    }

    std::string_view extract_string(std::string_view json, const std::string& key) {
        std::string search = "\"" + key + "\":";
        size_t pos = json.find(search);
        if (pos == std::string_view::npos) return {};
        pos = json.find(':', pos) + 1;
        if (json[pos] != '"') return {};
        pos++;
        size_t start = pos;
        while (pos < json.size() && json[pos] != '"') pos++;
        return json.substr(start, pos - start);
    }

    int64_t extract_int(std::string_view json, const std::string& key) {
        std::string search = "\"" + key + "\":";
        size_t pos = json.find(search);
        if (pos == std::string_view::npos) return 0;
        pos = json.find(':', pos) + 1;
        size_t start = pos;
        while (pos < json.size() && isdigit(json[pos])) pos++;
        int64_t val = 0;
        for (size_t i = start; i < pos; i++) val = val * 10 + (json[i] - '0');
        return val;
    }

    std::vector<Level> parse_levels(std::string_view json, char side) {
        std::vector<Level> levels;
        std::string search = std::string("\"") + side + "\":[";

        std::string key;
        key += '"'; key += side; key += "\":[";
        size_t pos = json.find(key);
        if (pos == std::string_view::npos) return levels;
        pos = json.find('[', pos);
        int depth = 1;
        size_t end_pos = pos + 1;
        while (end_pos < json.size() && depth > 0) {
            if (json[end_pos] == '[') depth++;
            else if (json[end_pos] == ']') depth--;
            end_pos++;
        }
        size_t cur = pos + 1;
        while (cur < end_pos) {
            while (cur < end_pos && json[cur] != '[') cur++;
            if (cur >= end_pos) break;
            cur++;
            while (cur < end_pos && json[cur] != '"') cur++;
            cur++;
            size_t pstart = cur;
            while (cur < end_pos && json[cur] != '"') cur++;
            std::string price_str(json.substr(pstart, cur - pstart));
            cur++;
            while (cur < end_pos && json[cur] != '"') cur++;
            cur++;
            size_t vstart = cur;
            while (cur < end_pos && json[cur] != '"') cur++;
            std::string vol_str(json.substr(vstart, cur - vstart));
            cur++;
            Level lv;
            lv.price_str = price_str;
            lv.vol_str = vol_str;
            lv.price_int = price_to_int(price_str);
            lv.vol_int = volume_to_int(vol_str);
            levels.push_back(std::move(lv));
        }
        return levels;
    }


    int count_frac_digits(const std::string& s) {
        size_t dot = s.find('.');
        if (dot == std::string_view::npos) return 0;
        return (int)(s.size() - dot - 1);
    }


    std::string encode_level_full(const Level& lv) {
        std::string result;
        result += (char)('0' + count_frac_digits(lv.price_str));
        result += (char)('0' + count_frac_digits(lv.vol_str));
        result += encode_base85(lv.price_int);
        result += ':';
        result += encode_base85(lv.vol_int);
        return result;
    }


    std::string encode_level_delta(const Level& cur, const Level& prev) {
        bool price_changed = (cur.price_int != prev.price_int) ||
                             (count_frac_digits(cur.price_str) != count_frac_digits(prev.price_str));
        bool vol_changed = (cur.vol_int != prev.vol_int) ||
                           (count_frac_digits(cur.vol_str) != count_frac_digits(prev.vol_str));

        int64_t price_delta = cur.price_int - prev.price_int;
        int64_t vol_delta = cur.vol_int - prev.vol_int;

        std::string result;
        if (!price_changed && !vol_changed) {
            result += '=';
        } else if (!price_changed) {
            result += '~';
            result += (char)('0' + count_frac_digits(cur.vol_str));
            result += encode_base85(zigzag(vol_delta));
        } else if (!vol_changed) {
            result += '^';
            result += (char)('0' + count_frac_digits(cur.price_str));
            result += encode_base85(zigzag(price_delta));
        } else {
            result += '*';
            result += (char)('0' + count_frac_digits(cur.price_str));
            result += encode_base85(zigzag(price_delta));
            result += ':';
            result += (char)('0' + count_frac_digits(cur.vol_str));
            result += encode_base85(zigzag(vol_delta));
        }
        return result;
    }

public:
    Encoder() = default;

    std::string operator()(std::string_view json) {
        std::string encoded;

        int64_t E = extract_int(json, "E");
        int64_t T = extract_int(json, "T");
        int64_t U = extract_int(json, "U");
        int64_t u = extract_int(json, "u");
        int64_t pu = extract_int(json, "pu");
        std::string symbol(extract_string(json, "s"));
        auto bids = parse_levels(json, 'b');
        auto asks = parse_levels(json, 'a');

        if (!has_prev) {
            encoded += 'F';
            encoded += encode_base85(E); encoded += '|';
            encoded += encode_base85(T); encoded += '|';
            encoded += encode_base85(U); encoded += '|';
            encoded += encode_base85(u); encoded += '|';
            encoded += encode_base85(pu); encoded += '|';
            encoded += symbol; encoded += '|';

            for (size_t i = 0; i < bids.size(); i++) {
                if (i > 0) encoded += ';';
                encoded += encode_level_full(bids[i]);
            }
            encoded += '|';
            for (size_t i = 0; i < asks.size(); i++) {
                if (i > 0) encoded += ';';
                encoded += encode_level_full(asks[i]);
            }

            prev_bids = bids;
            prev_asks = asks;
            prev_E = E; prev_T = T; prev_U = U; prev_u = u; prev_pu = pu;
            has_prev = true;
        } else {
            encoded += 'D';
            encoded += encode_base85(zigzag(E - prev_E)); encoded += '|';
            encoded += encode_base85(zigzag(T - prev_T)); encoded += '|';
            encoded += encode_base85(zigzag(U - prev_U)); encoded += '|';
            encoded += encode_base85(zigzag(u - prev_u)); encoded += '|';
            encoded += encode_base85(zigzag(pu - prev_pu)); encoded += '|';
            encoded += symbol; encoded += '|';

            for (size_t i = 0; i < 20; i++) {
                if (i > 0) encoded += ';';
                encoded += encode_level_delta(bids[i], prev_bids[i]);
            }
            encoded += '|';
            for (size_t i = 0; i < 20; i++) {
                if (i > 0) encoded += ';';
                encoded += encode_level_delta(asks[i], prev_asks[i]);
            }

            prev_bids = bids;
            prev_asks = asks;
            prev_E = E; prev_T = T; prev_U = U; prev_u = u; prev_pu = pu;
        }

        return encoded;
    }
};

class Decoder {
private:
    struct Level {
        int64_t price_int;
        int64_t vol_int;
        int price_frac;  
        int vol_frac;   
    };

    std::vector<Level> prev_bids;
    std::vector<Level> prev_asks;
    int64_t prev_E = 0, prev_T = 0, prev_U = 0, prev_u = 0, prev_pu = 0;
    bool has_prev = false;

    static constexpr char BASE85_ALPHABET[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()+-./<>?@[]_{},'`";

    int find_in_alphabet(char c) {
        for (int i = 0; i < 85; i++)
            if (BASE85_ALPHABET[i] == c) return i;
        return -1;
    }

    uint64_t decode_base85(std::string_view s) {
        uint64_t result = 0;
        for (char c : s) result = result * 85 + find_in_alphabet(c);
        return result;
    }

    int64_t zigzag_decode(uint64_t n) {
        return (n >> 1) ^ (-(int64_t)(n & 1));
    }


    std::string format_number(int64_t n, int frac_digits) {
        bool negative = n < 0;
        if (negative) n = -n;


        static const int SCALE = 8;

        int64_t divisor = 1;
        for (int i = 0; i < SCALE - frac_digits; i++) divisor *= 10;
        int64_t normalized = n / divisor;

        int64_t int_part = normalized;
        int64_t frac_part = 0;
        if (frac_digits > 0) {
            int64_t frac_scale = 1;
            for (int i = 0; i < frac_digits; i++) frac_scale *= 10;
            int_part = normalized / frac_scale;
            frac_part = normalized % frac_scale;
        }

        std::string result;
        if (negative) result += '-';
        result += std::to_string(int_part);
        if (frac_digits > 0) {
            result += '.';
            std::string frac_str = std::to_string(frac_part);
       
            while ((int)frac_str.size() < frac_digits) frac_str = "0" + frac_str;
            result += frac_str;
        }
        return result;
    }

    std::string_view read_until(std::string_view data, size_t& pos, char delim) {
        size_t start = pos;
        while (pos < data.size() && data[pos] != delim) pos++;
        std::string_view result = data.substr(start, pos - start);
        if (pos < data.size() && data[pos] == delim) pos++;
        return result;
    }

    std::string_view read_base85_field(std::string_view data, size_t& pos) {
        size_t start = pos;
        while (pos < data.size() && data[pos] != '|' && data[pos] != ';' &&
               data[pos] != ':' && data[pos] != '=' && data[pos] != '~' &&
               data[pos] != '^' && data[pos] != '*') {
            pos++;
        }
        return data.substr(start, pos - start);
    }


    Level read_level_full(std::string_view data, size_t& pos) {
        Level lv;
        lv.price_frac = data[pos] - '0'; pos++;
        lv.vol_frac   = data[pos] - '0'; pos++;

        size_t pstart = pos;
        while (pos < data.size() && data[pos] != ':' && data[pos] != ';' && data[pos] != '|') pos++;
        lv.price_int = (int64_t)decode_base85(data.substr(pstart, pos - pstart));
        if (pos < data.size() && data[pos] == ':') pos++;
        size_t vstart = pos;
        while (pos < data.size() && data[pos] != ';' && data[pos] != '|') pos++;
        lv.vol_int = (int64_t)decode_base85(data.substr(vstart, pos - vstart));
        return lv;
    }

public:
    Decoder() = default;

    std::string operator()(std::string_view encoded) {
        size_t pos = 0;
        char type = encoded[pos++];
        std::string symbol;

        if (type == 'F') {
            std::string_view E_str  = read_until(encoded, pos, '|');
            std::string_view T_str  = read_until(encoded, pos, '|');
            std::string_view U_str  = read_until(encoded, pos, '|');
            std::string_view u_str  = read_until(encoded, pos, '|');
            std::string_view pu_str = read_until(encoded, pos, '|');
            symbol = std::string(read_until(encoded, pos, '|'));

            prev_E = (int64_t)decode_base85(E_str);
            prev_T = (int64_t)decode_base85(T_str);
            prev_U = (int64_t)decode_base85(U_str);
            prev_u = (int64_t)decode_base85(u_str);
            prev_pu = (int64_t)decode_base85(pu_str);

            prev_bids.clear();
   
            while (pos < encoded.size() && encoded[pos] != '|') {
                if (!prev_bids.empty()) {
                    if (encoded[pos] == ';') pos++;
                }
                prev_bids.push_back(read_level_full(encoded, pos));
            }
            if (pos < encoded.size() && encoded[pos] == '|') pos++;

            prev_asks.clear();
            while (pos < encoded.size()) {
                if (!prev_asks.empty()) {
                    if (pos < encoded.size() && encoded[pos] == ';') pos++;
                }
                if (pos >= encoded.size()) break;
                prev_asks.push_back(read_level_full(encoded, pos));
            }

            has_prev = true;

        } else if (type == 'D') {
            std::string_view E_delta  = read_until(encoded, pos, '|');
            std::string_view T_delta  = read_until(encoded, pos, '|');
            std::string_view U_delta  = read_until(encoded, pos, '|');
            std::string_view u_delta  = read_until(encoded, pos, '|');
            std::string_view pu_delta = read_until(encoded, pos, '|');
            symbol = std::string(read_until(encoded, pos, '|'));

            prev_E  += zigzag_decode(decode_base85(E_delta));
            prev_T  += zigzag_decode(decode_base85(T_delta));
            prev_U  += zigzag_decode(decode_base85(U_delta));
            prev_u  += zigzag_decode(decode_base85(u_delta));
            prev_pu += zigzag_decode(decode_base85(pu_delta));

   
            for (int i = 0; i < 20; i++) {
                if (i > 0 && pos < encoded.size() && encoded[pos] == ';') pos++;
                char marker = encoded[pos++];

                if (marker == '=') {
                    // ничего
                } else if (marker == '~') {
                    int new_vol_frac = encoded[pos++] - '0';
                    std::string_view vol_enc = read_base85_field(encoded, pos);
                    int64_t vol_delta = zigzag_decode(decode_base85(vol_enc));
                    if (i < (int)prev_bids.size()) {
                        prev_bids[i].vol_int += vol_delta;
                        prev_bids[i].vol_frac = new_vol_frac;
                    }
                } else if (marker == '^') {
                    int new_price_frac = encoded[pos++] - '0';
                    std::string_view price_enc = read_base85_field(encoded, pos);
                    int64_t price_delta = zigzag_decode(decode_base85(price_enc));
                    if (i < (int)prev_bids.size()) {
                        prev_bids[i].price_int += price_delta;
                        prev_bids[i].price_frac = new_price_frac;
                    }
                } else if (marker == '*') {
                    int new_price_frac = encoded[pos++] - '0';
                    std::string_view price_enc = read_base85_field(encoded, pos);
                    if (pos < encoded.size() && encoded[pos] == ':') pos++;
                    int new_vol_frac = encoded[pos++] - '0';
                    std::string_view vol_enc = read_base85_field(encoded, pos);
                    int64_t price_delta = zigzag_decode(decode_base85(price_enc));
                    int64_t vol_delta   = zigzag_decode(decode_base85(vol_enc));
                    if (i < (int)prev_bids.size()) {
                        prev_bids[i].price_int += price_delta;
                        prev_bids[i].price_frac = new_price_frac;
                        prev_bids[i].vol_int += vol_delta;
                        prev_bids[i].vol_frac = new_vol_frac;
                    }
                }
            }

            if (pos < encoded.size() && encoded[pos] == '|') pos++;


            for (int i = 0; i < 20; i++) {
                if (i > 0 && pos < encoded.size() && encoded[pos] == ';') pos++;
                char marker = encoded[pos++];

                if (marker == '=') {
                    // ничего
                } else if (marker == '~') {
                    int new_vol_frac = encoded[pos++] - '0';
                    std::string_view vol_enc = read_base85_field(encoded, pos);
                    int64_t vol_delta = zigzag_decode(decode_base85(vol_enc));
                    if (i < (int)prev_asks.size()) {
                        prev_asks[i].vol_int += vol_delta;
                        prev_asks[i].vol_frac = new_vol_frac;
                    }
                } else if (marker == '^') {
                    int new_price_frac = encoded[pos++] - '0';
                    std::string_view price_enc = read_base85_field(encoded, pos);
                    int64_t price_delta = zigzag_decode(decode_base85(price_enc));
                    if (i < (int)prev_asks.size()) {
                        prev_asks[i].price_int += price_delta;
                        prev_asks[i].price_frac = new_price_frac;
                    }
                } else if (marker == '*') {
                    int new_price_frac = encoded[pos++] - '0';
                    std::string_view price_enc = read_base85_field(encoded, pos);
                    if (pos < encoded.size() && encoded[pos] == ':') pos++;
                    int new_vol_frac = encoded[pos++] - '0';
                    std::string_view vol_enc = read_base85_field(encoded, pos);
                    int64_t price_delta = zigzag_decode(decode_base85(price_enc));
                    int64_t vol_delta   = zigzag_decode(decode_base85(vol_enc));
                    if (i < (int)prev_asks.size()) {
                        prev_asks[i].price_int += price_delta;
                        prev_asks[i].price_frac = new_price_frac;
                        prev_asks[i].vol_int += vol_delta;
                        prev_asks[i].vol_frac = new_vol_frac;
                    }
                }
            }
        }

        std::string decoded;
        decoded  = "{\"e\":\"depthUpdate\",";
        decoded += "\"E\":" + std::to_string(prev_E) + ",";
        decoded += "\"T\":" + std::to_string(prev_T) + ",";
        decoded += "\"s\":\"" + symbol + "\",";
        decoded += "\"U\":" + std::to_string(prev_U) + ",";
        decoded += "\"u\":" + std::to_string(prev_u) + ",";
        decoded += "\"pu\":" + std::to_string(prev_pu) + ",";
        decoded += "\"b\":[";

        for (size_t i = 0; i < prev_bids.size(); i++) {
            if (i > 0) decoded += ",";
            decoded += "[\"" + format_number(prev_bids[i].price_int, prev_bids[i].price_frac) + "\","
                     + "\"" + format_number(prev_bids[i].vol_int,   prev_bids[i].vol_frac)   + "\"]";
        }
        decoded += "],\"a\":[";
        for (size_t i = 0; i < prev_asks.size(); i++) {
            if (i > 0) decoded += ",";
            decoded += "[\"" + format_number(prev_asks[i].price_int, prev_asks[i].price_frac) + "\","
                     + "\"" + format_number(prev_asks[i].vol_int,   prev_asks[i].vol_frac)   + "\"]";
        }
        decoded += "]}";
        return decoded;
    }
};

int main() {
    Encoder encoder;
    Decoder decoder;
    std::string snapshot1 = R"({"e":"depthUpdate","E":1761838079877,"T":1761838079874,"s":"ETHUSDT","U":9034234411260,"u":9034234415746,"pu":9034234411215,"b":[["3781.70","11.286"],["3781.69","0.244"],["3781.68","16.577"],["3781.67","0.006"],["3781.66","0.006"],["3781.65","1.038"],["3781.64","0.011"],["3781.63","0.017"],["3781.62","1.361"],["3781.61","1.496"],["3781.60","0.034"],["3781.59","0.006"],["3781.58","0.011"],["3781.57","0.046"],["3781.56","0.017"],["3781.55","0.013"],["3781.54","0.021"],["3781.53","1.060"],["3781.52","0.007"],["3781.51","0.023"]],"a":[["3781.71","180.853"],["3781.72","0.978"],["3781.73","0.712"],["3781.74","0.032"],["3781.75","0.662"],["3781.76","0.006"],["3781.77","0.135"],["3781.78","0.032"],["3781.79","0.006"],["3781.80","0.030"],["3781.82","0.694"],["3781.83","0.017"],["3781.84","1.392"],["3781.86","0.043"],["3781.87","0.668"],["3781.88","0.011"],["3781.90","0.049"],["3781.91","0.006"],["3781.92","0.013"],["3781.93","2.574"]]})";
    std::string snapshot2 = R"({"e":"depthUpdate","E":1761838079905,"T":1761838079905,"s":"BTCUSDT","U":9034234414354,"u":9034234417973,"pu":9034234414248,"b":[["107842.00","1.937"],["107841.90","0.036"],["107841.30","0.002"],["107840.90","0.052"],["107840.70","0.002"],["107840.60","0.001"],["107840.50","0.005"],["107840.00","0.002"],["107839.80","0.004"],["107839.60","0.009"],["107839.50","0.003"],["107839.40","0.078"],["107839.20","0.002"],["107839.00","0.001"],["107838.90","0.002"],["107838.70","0.005"],["107838.60","0.002"],["107838.50","0.001"],["107838.40","0.480"],["107838.30","0.001"]],"a":[["107842.10","7.801"],["107842.20","0.010"],["107842.30","0.694"],["107842.40","0.042"],["107842.80","0.002"],["107842.90","0.002"],["107843.50","0.139"],["107843.70","0.002"],["107843.90","0.002"],["107844.00","0.725"],["107844.10","0.093"],["107844.50","0.002"],["107844.60","0.003"],["107845.00","0.003"],["107845.10","0.004"],["107845.60","0.003"],["107845.70","0.002"],["107846.20","0.139"],["107846.30","0.185"],["107846.40","0.006"]]})";
    std::string snapshot3 = R"({"e":"depthUpdate","E":1761838079910,"T":1761838079904,"s":"XRPUSDT","U":9034234414623,"u":9034234417909,"pu":9034234414314,"b":[["2.4653","41943.7"],["2.4652","323.9"],["2.4651","6908.4"],["2.4650","32616.8"],["2.4649","772.9"],["2.4648","3783.7"],["2.4647","5451.1"],["2.4646","14588.1"],["2.4645","22922.2"],["2.4644","5913.7"],["2.4643","10131.0"],["2.4642","7087.0"],["2.4641","39723.5"],["2.4640","53943.1"],["2.4639","53442.5"],["2.4638","4760.4"],["2.4637","13749.7"],["2.4636","6313.2"],["2.4635","17388.5"],["2.4634","10673.5"]],"a":[["2.4654","53239.2"],["2.4655","12840.7"],["2.4656","14133.5"],["2.4657","11548.8"],["2.4658","15577.6"],["2.4659","10470.0"],["2.4660","31050.6"],["2.4661","17687.3"],["2.4662","6673.2"],["2.4663","15545.2"],["2.4664","57686.5"],["2.4665","4888.6"],["2.4666","17676.9"],["2.4667","5041.7"],["2.4668","11332.5"],["2.4669","6496.0"],["2.4670","66350.4"],["2.4671","30991.5"],["2.4672","21302.4"],["2.4673","25913.9"]]})";
   


    std::string encoded1 = encoder(snapshot1);
    std::string encoded2 = encoder(snapshot2);
    std::string encoded3 = encoder(snapshot3);

    std::string decoded1 = decoder(encoded1);
    std::string decoded2 = decoder(encoded2);
    std::string decoded3 = decoder(encoded3);

    bool result = (snapshot1 == decoded1) && 
              (snapshot2 == decoded2) && 
              (snapshot3 == decoded3);

    std::cout << snapshot1.size() + snapshot2.size() + snapshot3.size() << " "<< encoded1.size() + encoded2.size() + encoded3.size() << std::endl;
    std::cout << (result ? "ALL PASS" : "FAIL") << std::endl;

    return 0;
}