SET NAMES utf8mb4;
USE bookstore;

DROP PROCEDURE IF EXISTS demoAccounts;
DROP PROCEDURE IF EXISTS findAccount;
DROP PROCEDURE IF EXISTS registerBuyer;
DROP PROCEDURE IF EXISTS registerSeller;
DROP PROCEDURE IF EXISTS registerAccountCore;

DELIMITER //
CREATE PROCEDURE registerAccountCore(
    IN p_role VARCHAR(16), IN p_username TEXT, IN p_hash TEXT,
    IN p_name TEXT, IN p_email TEXT, IN p_phone TEXT)
SQL SECURITY INVOKER
BEGIN
    DECLARE EXIT HANDLER FOR 1062
        SELECT 'Duplicate' AS result, p_role AS accountRole, p_username AS username;
    SET p_username = TRIM(p_username), p_name = TRIM(p_name),
        p_email = TRIM(p_email), p_phone = TRIM(p_phone);

    IF p_role IS NULL OR p_role NOT IN ('Buyer','Seller')
       OR p_username IS NULL OR CHAR_LENGTH(p_username) NOT BETWEEN 1 AND 255
       OR p_name IS NULL OR CHAR_LENGTH(p_name) NOT BETWEEN 1 AND IF(p_role='Buyer',100,150)
       OR REGEXP_LIKE(CONCAT(p_username,p_name),'[[:cntrl:]]') THEN
        SELECT 'InvalidProfile' AS result;
    ELSEIF p_email IS NULL OR CHAR_LENGTH(p_email)>254
       OR NOT REGEXP_LIKE(p_email,'^[^@[:space:][:cntrl:]]+@[^@[:space:][:cntrl:]]+[.][^@[:space:][:cntrl:].]+$')
       OR LEFT(p_email,1)='.' OR LOCATE('..',p_email)>0
       OR LOCATE('.@',p_email)>0 OR LOCATE('@.',p_email)>0 THEN
        SELECT 'InvalidEmail' AS result;
    ELSEIF p_phone IS NULL OR NOT REGEXP_LIKE(p_phone,'^[+]?[0-9]{8,15}$')
       OR REGEXP_LIKE(p_phone,'[[:cntrl:]]') THEN
        SELECT 'InvalidPhone' AS result;
    ELSEIF p_hash IS NULL OR CHAR_LENGTH(p_hash)<>118
       OR NOT REGEXP_LIKE(p_hash,'^pbkdf2-sha256[$]600000[$][0-9a-f]{32}[$][0-9a-f]{64}$','c') THEN
        SELECT 'InvalidHash' AS result;
    ELSE
        -- 同角色重複由唯一鍵攔截。兩個書店代碼已於 02 分配，新賣家不接管舊書。
        IF p_role='Buyer' THEN
            INSERT INTO buyers(username,passwordHash,fullName,email,phone)
            VALUES(p_username,p_hash,p_name,p_email,p_phone);
        ELSE
            INSERT INTO sellers(username,passwordHash,storeKey,storeName,email,phone)
            VALUES(p_username,p_hash,NULL,p_name,p_email,p_phone);
        END IF;
        SELECT 'Success' AS result, p_role AS accountRole,
               LAST_INSERT_ID() AS accountId, p_username AS username;
    END IF;
END//

CREATE PROCEDURE registerBuyer(IN p_username TEXT, IN p_hash TEXT, IN p_fullName TEXT,
                               IN p_email TEXT, IN p_phone TEXT)
SQL SECURITY INVOKER
BEGIN
    CALL registerAccountCore('Buyer',p_username,p_hash,p_fullName,p_email,p_phone);
END//

CREATE PROCEDURE registerSeller(IN p_username TEXT, IN p_hash TEXT, IN p_storeName TEXT,
                                IN p_email TEXT, IN p_phone TEXT)
SQL SECURITY INVOKER
BEGIN
    CALL registerAccountCore('Seller',p_username,p_hash,p_storeName,p_email,p_phone);
END//

-- 只查詢非敏感欄位，不代表登入成功。
CREATE PROCEDURE findAccount(IN p_role VARCHAR(16), IN p_username VARCHAR(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_bin)
SQL SECURITY INVOKER
BEGIN
    IF p_role='Buyer' THEN
        SELECT buyerId,username,fullName,createdAt FROM buyers
        WHERE username=TRIM(p_username) COLLATE utf8mb4_0900_bin;
    ELSEIF p_role='Seller' THEN
        SELECT sellerId,username,storeName,storeKey,createdAt FROM sellers
        WHERE username=TRIM(p_username) COLLATE utf8mb4_0900_bin;
    ELSE
        SELECT 'InvalidRole' AS result;
    END IF;
END//

-- 手動執行 CALL demoAccounts(); 使用獨立連線，勿在其他交易中執行。
-- 交易回滾會移除測試列，但自動編號可能跳號。測試用雜湊來自拋棄式隨機密碼。
CREATE PROCEDURE demoAccounts()
SQL SECURITY INVOKER
BEGIN
    DECLARE v_user VARCHAR(64);
    DECLARE v_hash VARCHAR(255);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;
    SET v_user = CONCAT('test_',LEFT(UUID(),8));
    SET v_hash = 'pbkdf2-sha256$600000$2337da12ac1b883e729579d1fdde3260$8d331e7afb35aabc26bd01ee9e8e05b41f0f58a848f2539564de08789a701e05';
    START TRANSACTION;
    CALL registerBuyer(v_user,v_hash,'測試讀者','reader@example.invalid','0000000001');
    CALL registerBuyer(v_user,v_hash,'測試讀者','reader@example.invalid','0000000001');
    CALL registerSeller(v_user,'pbkdf2-sha256$600000$949a441e707863e0520f1625401b83a4$b6b216cc3485e68b102bb04919053dc560c6a215faef528c295b42545faeb7fa','測試書店','shop@example.invalid','0000000002');
    CALL findAccount('Buyer',v_user);
    CALL findAccount('Seller',v_user);
    CALL registerBuyer(v_user,v_hash,'測試讀者','bad-email','0000000001');
    CALL registerBuyer(v_user,v_hash,'測試讀者','reader@example.invalid','123');
    ROLLBACK;
    SELECT (SELECT COUNT(*) FROM buyers WHERE username=v_user) AS test_buyers_left,
           (SELECT COUNT(*) FROM sellers WHERE username=v_user) AS test_sellers_left,
           (SELECT COUNT(*) FROM buyers) AS buyer_count,
           (SELECT COUNT(*) FROM sellers) AS seller_count;
END//
DELIMITER ;

CALL findAccount('Buyer','buyer01');
CALL findAccount('Seller','seller01');
