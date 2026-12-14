# qlearn

Code structure:
Make structs for two character sheets.
Have them randomly select melee attacks.
Note the winner and data.
Repeat.

Timeline:
Add potions
Add spells
Add movement
Add melee/ranged dynamics
Create a basic q-learning environment
    Create n_states, n_actions, goal_state, and a table

    Set hyperparameters. 
        learning rate (how much new info overrides old info) 0.8
        discount factor (how much future rewards are valued) 0.95
        exploration probability (probability of taking a random action) 0.2
        epochs (number of training episodes)

    Define the state transition function
        0 -> left
        1 -> right
        2 -> up
        3 -> down

    Make the algorithm
        At each step:
        Choose an action based using epsilon-greedy policy
        Move to the next state based on that action
        Update the Q-value using the Bellman equation
        End the episode if the goal is reached

    Output the learned Q-Table