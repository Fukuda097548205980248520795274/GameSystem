class Enemy
{
    int hp_ = 100;

    Enemy()
    {
    }

    void Initialize()
    {
    }

    void Update()
    {
    }


    void TakeDamage(int amount)
    {
        hp_ -= amount;
        Log("敵がダメージを受けた: -" + amount + " (残りHP: " + hp_ + ")");

        if (hp_ <= 0)
        {
            Destroy(GetSelfEntity());
        }
    }
}
