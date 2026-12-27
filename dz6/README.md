# **HW6. Логика Хоара и слабые предусловия**

## **1. minElem**

```plaintext
minElem(a: int[])
  requires length(a) > 0
  returns m: int
  ensures (forall(k: int | not (0 <= k and k < length(a)) or m <= a[k]))
      and (exists(j: int | 0 <= j and j < length(a) and a[j] == m))
  uses i: int
{
  m = a[0];
  i = 1;
  while (i < length(a))
    invariant 1 <= i and i <= length(a)
      and (forall(k: int | not (0 <= k and k < i) or m <= a[k]))
      and (exists(j: int | 0 <= j and j < i and a[j] == m))
  {
    if (a[i] < m) m = a[i];
    i = i + 1;
  }
}
```

**Спецификация.** \\(n = length(a)\\).

\\[ P\equiv n>0 \\]

\\[ Q\equiv (\forall k.\ 0\leq k\<n\rightarrow m\leq a[k]) \land (\exists j.\ 0\leq j\<n\land a[j]=m) \\]

\\[ I\equiv 1\leq i\leq n \land (\forall k.\ 0\leq k\<i\rightarrow m\leq a[k]) \land (\exists j.\ 0\leq j\<i\land a[j]=m) \\]

\\[ V=n-i \\]

\\[ B\equiv i\<n \\]

**Определённость.**

Каждое обращение к `a[e]` требует:

\\[ def(a[e])\equiv 0\leq e\<n \\]

- `a[0]`: \\(0\<n\\), следует из \\(P\\).
- `a[i]` в цикле: \\(0\leq i\<n\\), следует из \\(1\leq i\\) (инвариант) и \\(i\<n\\) (условие цикла).

**Три условия инварианта.**

**Инициализация.**

\\[ wp(m=a[0];\ i=1,I) \\]

После подстановки:

\\[ 0\leq0\<n \land 1\leq1\leq n \\]

\\[ \land(\forall k.\ 0\leq k<1\rightarrow a[0]\leq a[k]) \\]

\\[ \land(\exists j.\ 0\leq j<1\land a[j]=a[0]) \\]

Из \\(P:n>0\\) следует \\(1\leq n\\).

Для \\(k=0\\): \\(a[0]\leq a[0]\\).

Для \\(j=0\\): \\(a[0]=a[0]\\).

Следовательно, всё выражение сводится к \\(n>0\\), то есть к \\(P\\). ✔

**Сохранение.**

\\[ I\land i\<n\Rightarrow wp(if\ldots;\ i=i+1,I) \\]

Сначала вычислим wp для увеличения индекса:

\\[ wp(i=i+1,I)= \\]

\\[ 1\leq i+1\leq n \\]

\\[ \land(\forall k.\ 0\leq k\<i+1\rightarrow m\leq a[k]) \\]

\\[ \land(\exists j.\ 0\leq j\<i+1\land a[j]=m) \\]

Обозначим это выражение \\(I_1(m)\\).

Для ветвления:

\\[ wp(if(a[i]\<m)\ m=a[i];,I_1)= \\]

\\[ def(a[i]) \land (a[i]\<m\rightarrow I_1[m/a[i]]) \\]

\\[ \land(a[i]\geq m\rightarrow I_1(m)) \\]

Рассмотрим обе ветки.

**Ветка&#x20;**\\(a[i]\<m\\)**.**

После присваивания \\(m=a[i]\\):

- \\(1\leq i+1\leq n\\) следует из \\(1\leq i\<n\\).
- Для всех \\(k\<i\\): из старого инварианта \\(m\leq a[k]\\), а из условия ветки \\(a[i]\<m\\). Поэтому \\(a[i]\leq a[k]\\).
- Для \\(k=i\\): \\(a[i]\leq a[i]\\).
- В качестве \\(j\\) можно взять \\(j=i\\), поскольку \\(a[i]=m'\\).

Следовательно, \\(I_1[m/a[i]]\\) выполняется. ✔

**Ветка&#x20;**\\(a[i]\geq m\\)**.**

Переменная \\(m\\) не изменяется.

- Для всех \\(k\<i\\): \\(m\leq a[k]\\) следует из \\(I\\).
- Для \\(k=i\\): \\(m\leq a[i]\\) следует из условия ветки.
- Существование \\(j\<i\\), для которого \\(a[j]=m\\), следует из \\(I\\).
- \\(1\leq i+1\leq n\\) следует из \\(1\leq i\<n\\).

Следовательно, \\(I_1(m)\\) выполняется. ✔

**Выход.**

\\[ I\land\neg(i\<n)\Rightarrow Q \\]

Из \\(i\leq n\\) и \\(i\geq n\\) получаем \\(i=n\\).

Подставляя \\(i=n\\) в инвариант, получаем:

\\[ (\forall k.\ 0\leq k\<n\rightarrow m\leq a[k]) \\]

\\[ \land(\exists j.\ 0\leq j\<n\land a[j]=m) \\]

Это ровно \\(Q\\). ✔

**Завершение.**

\\[ V=n-i \\]

- \\(I\land i\<n\Rightarrow V>0\\).
- После каждой итерации \\(i'=i+1\\):

\\[ V'=n-(i+1)=V-1\<V \\]

\- \\(V\geq0\\) следует из \\(i\leq n\\).

Следовательно, цикл завершается. ✔

## **2. sumTo**

```plaintext
sumTo(n: int)
  requires n >= 0
  returns s: int
  ensures 2 * s == n * (n + 1)
  uses i: int
{
  s = 0;
  i = 0;
  while (i < n)
    invariant 0 <= i and i <= n and 2 * s == i * (i + 1)
  {
    i = i + 1;
    s = s + i;
  }
}
```

**Спецификация.**

\\[ P\equiv n\geq0 \\]

\\[ Q\equiv 2s=n(n+1) \\]

\\[ I\equiv 0\leq i\land i\leq n\land 2s=i(i+1) \\]

\\[ V=n-i \\]

\\[ B\equiv i\<n \\]

**Вычисление wp тела цикла относительно I.**

Тело выполняется в порядке:

```plaintext
i = i + 1;
s = s + i;
```

Сначала вычисляем wp последнего присваивания:

\\[ wp(s=s+i,I)= \\]

\\[ 0\leq i\land i\leq n\land 2(s+i)=i(i+1) \\]

Теперь учитываем первое присваивание:

\\[ wp(i=i+1,\cdot)= \\]

\\[ 0\leq i+1\land i+1\leq n \\]

\\[ \land 2(s+i+1)=(i+1)(i+2) \\]

Итак:

\\[ \boxed{ wp(C,I)= 0\leq i+1\land i+1\leq n \land 2(s+i+1)=(i+1)(i+2) } \\]

**Три условия инварианта.**

**Инициализация.**

\\[ P\Rightarrow wp(s=0;\ i=0,I) \\]

Подставляем \\(i=0\\), затем \\(s=0\\):

\\[ 0\leq0\land0\leq n\land2\cdot0=0(0+1) \\]

Это сводится к:

\\[ n\geq0 \\]

То есть ровно к \\(P\\). ✔

**Сохранение.**

\\[ I\land i\<n\Rightarrow wp(C,I) \\]

Проверяем составляющие:

- \\(0\leq i+1\\) следует из \\(0\leq i\\).
- \\(i+1\leq n\\) следует из \\(i\<n\\) для целых чисел.
- Для равенства:

\\[ 2(s+i+1)=2s+2i+2 \\]

Из инварианта \\(2s=i(i+1)\\):

\\[ =i(i+1)+2(i+1) \\]

\\[ =(i+1)(i+2) \\]

Все условия выполнены. ✔

**Выход.**

\\[ I\land\neg(i\<n)\Rightarrow Q \\]

Из \\(i\leq n\\) и \\(i\geq n\\) получаем \\(i=n\\).

Подставляя в инвариант:

\\[ 2s=n(n+1) \\]

Это ровно \\(Q\\). ✔

**Завершение.**

\\[ V=n-i \\]

- \\(I\land i\<n\Rightarrow V>0\\).
- После тела:

\\[ V'=n-(i+1)=V-1\<V \\]

\- \\(V\geq0\\) следует из \\(i\leq n\\).

Следовательно, цикл завершается. ✔

## **3. countPositive**

```plaintext
countPositive(n: int, a: int[])
  requires n >= 0 and length(a) >= n
  returns count: int
  ensures count == sum(k: int | 0 <= k and k < n, indicator(a[k] > 0))
  uses i: int
{
  i = 0;
  count = 0;
  while (i < n)
    invariant 0 <= i and i <= n
      and count == sum(k: int | 0 <= k and k < i, [a[k] > 0])
  {
    if (a[i] > 0)
      count = count + 1;
    i = i + 1;
  }
}
```

Здесь `sum` — математическая сумма, а `[A]` — индикатор истинности условия \\(A\\).

**Спецификация.**

\\[ P\equiv n\geq0\land length(a)\geq n \\]

\\[ Q\equiv count=\sum\_{k=0}^{n-1}[a[k]>0] \\]

\\[ I\equiv 0\leq i\leq n \land count=\sum\_{k=0}^{i-1}[a[k]>0] \\]

\\[ V=n-i \\]

\\[ B\equiv i\<n \\]

**Определённость.**

Обращение `a[i]` требует:

\\[ 0\leq i\<length(a) \\]

Из инварианта \\(i\geq0\\), условия цикла \\(i\<n\\) и предусловия \\(length(a)\geq n\\) получаем:

\\[ 0\leq i\<n\leq length(a) \\]

Следовательно, обращение к элементу массива определено. ✔

**Вычисление wp тела цикла относительно I.**

Обозначим:

\\[ S(i)=\sum\_{k=0}^{i-1}[a[k]>0] \\]

После увеличения индекса:

\\[ wp(i=i+1,I)= \\]

\\[ 0\leq i+1\leq n \land count=S(i+1) \\]

Обозначим это \\(I_1\\).

Для ветки `then`:

\\[ wp(count=count+1,I_1)= \\]

\\[ 0\leq i+1\leq n \land count+1=S(i+1) \\]

Для ветки `else`:

\\[ wp(skip,I_1)=I_1 \\]

Правило ветвления:

\\[ wp(if(a[i]>0)\ldots,I_1)= \\]

\\[ (a[i]>0\rightarrow count+1=S(i+1)) \\]

\\[ \land(a[i]\leq0\rightarrow count=S(i+1)) \\]

Используем:

\\[ S(i+1)=S(i)+[a[i]>0] \\]

Получаем:

\\[ \boxed{ wp(C,I)= 0\leq i+1\leq n \land count+ [a[i]>0]=S(i+1) } \\]

**Три условия инварианта.**

**Инициализация.**

\\[ wp(i=0;\ count=0,I) \\]

После подстановки:

\\[ 0\leq0\leq n \land 0=\sum\_{k=0}^{-1}[a[k]>0] \\]

Пустая сумма равна нулю, поэтому:

\\[ n\geq0 \\]

Это следует из \\(P\\). ✔

**Сохранение.**

\\[ I\land i\<n\Rightarrow wp(C,I) \\]

Из инварианта:

\\[ count=S(i) \\]

После выполнения ветвления:

\\[ count'=count+[a[i]>0] \\]

Следовательно:

\\[ count'=S(i)+[a[i]>0] \\]

\\[ =S(i+1) \\]

Также \\(0\leq i+1\leq n\\) следует из \\(0\leq i\\) и \\(i\<n\\).

Инвариант сохраняется. ✔

**Выход.**

\\[ I\land\neg(i\<n)\Rightarrow Q \\]

Из \\(i\leq n\\) и \\(i\geq n\\):

\\[ i=n \\]

Поэтому:

\\[ count=\sum\_{k=0}^{n-1}[a[k]>0] \\]

Это ровно \\(Q\\). ✔

**Завершение.**

\\[ V=n-i \\]

- \\(I\land i\<n\Rightarrow V>0\\).
- После тела \\(i'=i+1\\):

\\[ V'=n-(i+1)=V-1\<V \\]

\- \\(V\geq0\\) следует из \\(i\leq n\\).

Цикл завершается. ✔

## **4. divide**

```plaintext
divide(a: int, b: int)
  requires a >= 0 and b > 0
  returns q: int, r: int
  ensures a == q * b + r and 0 <= r and r < b
{
  q = 0;
  r = a;
  while (r >= b)
    invariant a == q * b + r and r >= 0 and b > 0
  {
    r = r - b;
    q = q + 1;
  }
}
```

**Спецификация.**

\\[ P\equiv a\geq0\land b>0 \\]

\\[ Q\equiv a=qb+r\land0\leq r\land r\<b \\]

\\[ I\equiv a=qb+r\land r\geq0\land b>0 \\]

\\[ V=r \\]

\\[ B\equiv r\geq b \\]

**Вычисление wp тела цикла относительно I.**

Тело выполняется в порядке:

```plaintext
r = r - b;
q = q + 1;
```

Сначала:

\\[ wp(q=q+1,I)= \\]

\\[ a=(q+1)b+r\land r\geq0\land b>0 \\]

Теперь учитываем первое присваивание:

\\[ wp(r=r-b,\cdot)= \\]

\\[ a=(q+1)b+(r-b) \\]

\\[ \land(r-b\geq0)\land b>0 \\]

Итак:

\\[ \boxed{ wp(C,I)= a=(q+1)b+(r-b) \land r-b\geq0 \land b>0 } \\]

**Три условия инварианта.**

**Инициализация.**

\\[ P\Rightarrow wp(q=0;\ r=a,I) \\]

Подставляем \\(q=0\\), \\(r=a\\):

\\[ a=0\cdot b+a \land a\geq0 \land b>0 \\]

Это сводится к:

\\[ a\geq0\land b>0 \\]

То есть ровно к \\(P\\). ✔

**Сохранение.**

\\[ I\land r\geq b\Rightarrow wp(C,I) \\]

Проверяем равенство:

\\[ (q+1)b+(r-b) \\]

\\[ =qb+b+r-b \\]

\\[ =qb+r=a \\]

Из условия цикла \\(r\geq b\\):

\\[ r-b\geq0 \\]

Также \\(b>0\\) следует из инварианта.

Следовательно, инвариант сохраняется. ✔

**Выход.**

\\[ I\land\neg(r\geq b)\Rightarrow Q \\]

Из условия выхода:

\\[ r\<b \\]

Из инварианта:

\\[ a=qb+r,\quad r\geq0,\quad b>0 \\]

Получаем:

\\[ a=qb+r\land0\leq r\land r\<b \\]

Это ровно \\(Q\\). ✔

**Завершение.**

\\[ V=r \\]

- \\(I\land r\geq b\Rightarrow r>0\\), поскольку \\(b>0\\).
- После тела:

\\[ V'=r-b\<r=V \\]

так как \\(b>0\\).

- \\(V'=r-b\geq0\\) следует из условия цикла \\(r\geq b\\).
- \\(V\geq0\\) следует из инварианта.

Вариант является неотрицательным целым числом и строго уменьшается. Следовательно, цикл завершается. ✔

## **8. Связь с проектом: автоматический VC-генератор**

| Конструкция Funny  | Правило                                                | Реализация                                               |
| ------------------ | ------------------------------------------------------ | -------------------------------------------------------- |
| `x = e;`           | \\(def(e)\land Q[x/e]\\)                               | Подстановка в формулу, проверка определённости выражения |
| `a[i]`             | \\(0\leq i\<length(a)\\)                               | Проверка границ массива                                  |
| Последовательность | \\(wp(S_1;S_2,Q)=wp(S_1,wp(S_2,Q))\\)                  | Обход операторов справа налево                           |
| `if / else`        | \\((B\rightarrow wp_1)\land(\neg B\rightarrow wp_2)\\) | Генерация условий для обеих ветвей                       |
| `skip`             | \\(wp(skip,Q)=Q\\)                                     | Формула остаётся неизменной                              |
| `while`            | Инвариант и отдельные VC                               | Проверка инициализации, сохранения и выхода              |
| Вариант цикла      | \\(V\geq0\land V'\<V\\)                                | Проверка завершения цикла                                |
| `forall / exists`  | Кванторная логика                                      | Формирование формул с кванторами                         |