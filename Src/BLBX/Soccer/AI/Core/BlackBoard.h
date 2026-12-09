#pragma once
#include <variant>
#include <string>
#include <unordered_map>
#include <memory>
#include <optional>
#include <DirectXMath.h>
#include <Windows.h>
//ブラックボードに登録できる値の型
using BBValue = std::variant<int, float, bool, std::string, DirectX::XMFLOAT3>;

/**
 * @brief AIの判断に使う情報を、キーとの値の組み合わせで保持する。
 * @details　自分いキーがなければ、親のブラックボードを検索する。
 * Setは自分への書き込み、削除処理は親のデータに作用する。
 */
class BlackBoard
{
private:
	//このブラックボード自身が保持するデータ
	std::unordered_map<std::string, BBValue> data;
	//共有情報を参照するための親BB。所有権は持たない
	BlackBoard* parent = nullptr;
public:
	/**
	 * @brief 親のブラックボードを指定して作成する。
	 * @param p 親BB。nulptrなら親を持たない。
	 */
	BlackBoard(BlackBoard* p = nullptr) : parent(p) {}
	/**
	 * @brief 自分のブラックボードへ値を登録・上書きする。
	 * @param key 情報を識別するキー。
	 * @param value 登録する値
	 */
	void Set(const std::string& key, BBValue value)
	{
		data[key] = value;
	}
	/**
	 * @brief 指定した型で値を取得する
	 * @tparam T 取得する値の型
	 * @param key 取得する情報のキー
	 * @return 値が見つかればそのコピー、未登録・型違いならnullopt。
	 * @details　自分いキーがない場合だけ親を検索する。
	 *			自分にキーがあり型が違う場合は、親へ進まない。
	 */
	template<typename T>
	std::optional<T> Get(const std::string& key) const
	{
        auto it = data.find(key);

        if (it != data.end()) 
		{
			if (const T* value = std::get_if<T>(&it->second))
			{
				return *value;
			}

			// キーは存在するが、要求した型と違う
#ifdef _DEBUG
			const std::string message =
				"[BlackBoard] Type mismatch: " + key + "\n";

			OutputDebugStringA(message.c_str());
#endif
			return std::nullopt;
        }
		//自分いキーがなければ、共有情報を持つ親を検索
        if (parent) 
		{
            return parent->Get<T>(key);
        }
		return std::nullopt;
    }
	/**
	 * @brief 値を取得し、取得元のブラックボードから削除する
	 * @tparam T 取得する値の型。
	 * @param key 取得・削除する情報のキー。
	 * @return 取得した値のコピー、未登録・型違いならnullopt
	 * @details 親で見つかった場合は親から削除する。
	 *			型が違う場合。データは削除しない。
	 */
	template<typename T>
	std::optional<T> GetAndRemove(const std::string& key)
	{
		auto it = data.find(key);

		if (it != data.end())
		{
			const T* value = std::get_if<T>(&it->second);

			if (!value)
			{
#ifdef _DEBUG
				const std::string message =
					"[BlackBoard::GetAndRemove] Type mismatch: " + key + "\n";

				OutputDebugStringA(message.c_str());
#endif
				return std::nullopt;
			}
			//削除するとvalueは使えなくなるため、先にコピーする
			T result = *value;
			data.erase(it);
			return result;
		}

		if (parent)
		{
			return parent->GetAndRemove<T>(key);
		}

		return std::nullopt;
	}
	/**
	 * @brief 指定したキーのデータを削除する。
	 * @param key 削除できたtrue,見つからなければfalse。
	 * @return 自分にキーはなかれば親を検索し、親のデータを削除する。
	 */
	bool Remove(const std::string& key)
	{
		auto it = data.find(key);
		if (it != data.end())
		{
			data.erase(it);
			return true;
		}
		if (parent)
		{
			return parent->Remove(key);
		}
		return false;
	}
	/**
	 * @brief 自分または親に、指定したキーが存在するか調べる。
	 * @param key 存在すればtrue、どこにもなければfalse。
	 * @return 登録されている値の型は確認しない。
	 */
	bool Has(const std::string& key) const
	{
		if (data.find(key) != data.end())
		{
			return true;
		}
		if (parent)
		{
			return parent->Has(key);
		}
		return false;
	}
	/**
	 * @brief 共有情報の参照先となる親ＢＢを設定する。
	 * @param p 親BB。nullptrを渡すと親との接続を解除する。
	 */
	void SetParent(BlackBoard* p) { parent = p; }
	/**
	 * @brief 親BBへのポインターを取得する。
	 * @return 親BB。未設定ならnullptr。
	 */
	BlackBoard* GetParent()const { return parent; }
};